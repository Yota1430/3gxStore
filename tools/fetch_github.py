import concurrent.futures as cf
import gzip
import hashlib
import io
import json
import re
import struct
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parent.parent
DATA_EXT = {".bmp", ".txt", ".bin", ".png", ".cwav", ".bcwav", ".inv", ".json", ".lang", ".dat", ".cfg", ".ini"}
MAX_ASSET = 64 * 1024 * 1024
MAX_MEMBER = 64 * 1024 * 1024
MAX_MEMBERS_TOTAL = 1024 * 1024 * 1024
MAX_VERSIONS = 30
MAX_COMMITS = 10
MAX_PAGES = 10
SCAN = 1
RISKS = {
    "pin": rb"(?i)luma[/\\]pin|(?<![a-z0-9_])pin\.bin|PINF\x01\x00",
    "luma-config": rb"(?i)luma[/\\]config\.bin",
    "luma-ini": rb"(?i)luma[/\\]config\.ini",
    "boot": rb"(?i)boot\.firm|boot9strap|arm9loaderhax|luma[/\\]payloads",
    "nand": rb"(?i)nand:/|ctrnand|twln:/",
}

def gh(path):
    for _ in range(4):
        r = subprocess.run(["gh", "api", path], capture_output=True, text=True, encoding="utf-8")
        if r.returncode == 0:
            return json.loads(r.stdout)
        if re.search(r"\(HTTP (404|409|451)\)", r.stderr):
            return None
        time.sleep(5)
    raise RuntimeError(f"GitHub から読めない: {path}: {r.stderr[:120]}")

def releases_of(repo):
    found = []
    for page in range(1, MAX_PAGES + 1):
        part = gh(f"repos/{repo}/releases?per_page=100&page={page}") or []
        found += part
        if len(part) < 100:
            break
    return sorted((r for r in found if not r["draft"]), key=lambda r: r["published_at"], reverse=True)

def safe(text):
    return re.sub(r'[^\w.()+-]', "_", text).strip(".") or "_"

def download(url, path, size):
    if path is not None and path.is_file() and (size is None or path.stat().st_size == size):
        return path.read_bytes()
    for i in range(3):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "3gx-catalog"})
            with urllib.request.urlopen(req, timeout=60) as r:
                data = r.read(MAX_ASSET + 1)
            if len(data) > MAX_ASSET or (size is not None and len(data) != size):
                raise ValueError("大きさが違う")
            if path is not None:
                path.parent.mkdir(parents=True, exist_ok=True)
                tmp = path.with_name(path.name + ".part")
                tmp.write_bytes(data)
                tmp.replace(path)
            return data
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return None
            error = e
        except Exception as e:
            error = e
        time.sleep(2 * (i + 1))
    raise RuntimeError(f"取れない: {url}: {error}")


def risks(data):
    views = (data, data[0::2], data[1::2])
    return sorted(name for name, pattern in RISKS.items() if any(re.search(pattern, view) for view in views))


def parse_3gx(data):
    fmt = {b"3GX$0001": 1, b"3GX$0002": 2, b"3GX$0003": 3}.get(data[:8])
    if fmt is None or len(data) < 0x94:
        return None
    u32 = lambda o: struct.unpack_from("<I", data, o)[0]

    def text(length, offset):
        n, o = u32(length), u32(offset)
        return data[o:o + n].split(b"\0")[0].decode("utf-8", "replace") if 0 < n < 4096 and o + n <= len(data) else ""

    if fmt == 1:
        code, code_off, ro, ro_off = u32(0x0C), u32(0x10), u32(0x14), u32(0x18)
        base = 0x34 if ro_off == code_off + code else 0x14
        strings, targets = base, base + 0x20
    else:
        strings, targets = 0x10, 0x80
    count, offset = u32(targets), u32(targets + 4)
    titles = []
    if 0 < count <= 256 and offset + count * 4 <= len(data):
        titles = [f"{u32(offset + 4 * i):08X}" for i in range(count)]
    mark = u32(0x0C) if fmt == 2 else 0
    if not titles and 0x94 <= mark <= len(data) - 8 and data[mark:mark + 4] == b"YTGT":
        count = u32(mark + 4)
        if 0 < count <= 256 and mark + 8 + count * 4 <= len(data):
            titles = [f"{u32(mark + 8 + 4 * i):08X}" for i in range(count)]
    return {"format": fmt, "targets": titles, "author": text(strings, strings + 4), "title": text(strings + 8, strings + 12),
            "summary": text(strings + 16, strings + 20), "risk": risks(data)}

def describe(name, data):
    out = {"size": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    if name.lower().endswith(".3gx"):
        info = parse_3gx(data)
        return {**out, "plugin": info} if info else None
    try:
        z = zipfile.ZipFile(io.BytesIO(data))
        infos = z.infolist()
    except (zipfile.BadZipFile, ValueError):
        return None
    members, seen, total = [], {}, 0
    for i in infos:
        key = i.orig_filename.replace("\\", "/")
        suffix = PurePosixPath(key).suffix.lower()
        seen[key] = seen.get(key, 0) + 1
        if i.is_dir() or i.flag_bits & 1 or i.file_size > MAX_MEMBER or i.compress_type not in (0, 8):
            continue
        is_plugin = suffix == ".3gx"
        if not is_plugin and (suffix not in DATA_EXT or i.file_size > 4 * 1024 * 1024):
            continue
        total += i.file_size
        if total > MAX_MEMBERS_TOTAL:
            return None
        try:
            body = z.read(i)
        except Exception:
            continue
        utf8 = bool(i.flag_bits & 0x800)
        m = {"name": key, "utf8": utf8, "raw": i.orig_filename.encode("utf-8" if utf8 else "cp437").hex(),
             "size": len(body), "sha256": hashlib.sha256(body).hexdigest()}
        if is_plugin:
            m["plugin"] = parse_3gx(body)
        members.append(m)
    for m in members:
        if seen[m["name"]] > 1:
            m["twice"] = True
    return {**out, "members": members} if any(m.get("plugin") for m in members) else None


def collect(repo, option, known, store, flagged):
    meta = gh(f"repos/{repo}")
    if meta is None:
        return {"repo": repo, "error": "リポジトリがない", "assets": {}}
    folder = store / repo.replace("/", "__") if store else None
    out = {"repo": meta["full_name"], "owner": meta["owner"]["login"], "stars": meta["stargazers_count"], "downloads": {}, "versions": [], "problems": [], "assets": {}}

    def wanted(name):
        return name.lower().endswith((".3gx", ".zip")) and not re.search(option.get("skip_assets", r"$^"), name, re.I)

    def look(name, url, size, stamp, digest, path):
        old = known.get(url)
        if old and old["stamp"] == stamp and old.get("scan") == SCAN:
            out["assets"][url] = old
            return old["info"]
        data = download(url, path, size)
        if data is None:
            return None
        if digest and hashlib.sha256(data).hexdigest() != digest:
            raise RuntimeError(f"SHA-256 が GitHub と違う: {name}")
        out["assets"][url] = {"stamp": stamp, "scan": SCAN, "info": describe(name, data)}
        info = out["assets"][url]["info"]
        if info:
            found = [info["plugin"]] if "plugin" in info else [m["plugin"] for m in info["members"] if m.get("plugin")]
            bad = sorted({r for p in found for r in p["risk"]} - set(option.get("allow", [])))
            if bad:
                flagged.append(f"{repo} {bad} {url}")
        return out["assets"][url]["info"]

    releases = releases_of(repo)
    out["downloads"] = {a["browser_download_url"]: a["download_count"] for r in releases for a in r["assets"] if wanted(a["name"])}
    for r in releases:
        assets = []
        for a in r["assets"]:
            if not wanted(a["name"]) or a["size"] > MAX_ASSET:
                continue
            digest = (a.get("digest") or "").removeprefix("sha256:")
            try:
                info = look(a["name"], a["browser_download_url"], a["size"], f"{a['id']} {a['size']} {a['updated_at']} {digest}", digest,
                            folder and folder / safe(r["tag_name"]) / safe(a["name"]))
            except RuntimeError as e:
                out["problems"].append(str(e))
                continue
            if info:
                assets.append({"name": a["name"], "url": a["browser_download_url"]})
        if assets:
            out["versions"].append({"version": r["tag_name"], "date": r["published_at"][:10], "prerelease": r["prerelease"], "assets": assets})
        if len(out["versions"]) >= MAX_VERSIONS:
            break
    if not out["versions"] or option.get("tree"):
        tree = gh(f"repos/{repo}/git/trees/{meta['default_branch']}?recursive=1") or {}
        for t in tree.get("tree", []):
            if t["type"] != "blob" or not t["path"].lower().endswith(".3gx") or re.search(option.get("skip_assets", r"$^"), t["path"], re.I):
                continue
            commits = gh(f"repos/{repo}/commits?path={urllib.parse.quote(t['path'])}&per_page={MAX_COMMITS}") or []
            for c in commits:
                sha = c["sha"]
                url = f"https://raw.githubusercontent.com/{meta['full_name']}/{sha}/{urllib.parse.quote(t['path'])}"
                try:
                    info = look("x.3gx", url, None, sha, "", folder and folder / sha[:10] / safe(t["path"]))
                except RuntimeError as e:
                    out["problems"].append(str(e))
                    continue
                if info:
                    out["versions"].append({"version": sha[:7], "date": c["commit"]["committer"]["date"][:10], "prerelease": False,
                                            "assets": [{"name": t["path"].split("/")[-1], "path": t["path"], "url": url}]})
    return out


def main():
    path = Path(sys.argv[1])
    store = Path(sys.argv[2]) if len(sys.argv) > 2 else None
    config = json.loads((ROOT / "github.json").read_text(encoding="utf-8"))
    old = {r.get("repo_key", r["repo"]).lower(): r for r in json.loads(gzip.decompress(path.read_bytes()))} if path.is_file() else {}

    flagged = []

    def one(repo, option):
        before = old.get(repo.lower())
        known = before["assets"] if before else {}
        try:
            now = collect(repo, option, known, store, flagged)
        except RuntimeError as e:
            if before is None:
                raise
            print(f"{repo}: 前の情報を使う: {e}", flush=True)
            return before
        new = len(set(now["assets"]) - set(known))
        if new or now.get("problems") or now.get("error"):
            print(f"{repo}: 新しいファイル {new}", now.get("problems") or "", now.get("error") or "", flush=True)
        now["repo_key"] = repo
        return now

    with cf.ThreadPoolExecutor(8) as ex:
        index = list(ex.map(lambda kv: one(*kv), config["repos"].items()))
    text = json.dumps(index, ensure_ascii=False, separators=(",", ":")).encode()
    path.write_bytes(gzip.compress(text, 9, mtime=0))
    if flagged:
        path.with_name("flagged.txt").write_text("\n".join(sorted(flagged)) + "\n", encoding="utf-8")
        print("\n".join(["危ない記述のある 3gx(載せない):"] + sorted(flagged)))
    print("リポジトリ", len(index), "版", sum(len(i.get("versions", [])) for i in index), f"{path.stat().st_size // 1024} KB")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
