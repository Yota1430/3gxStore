import gzip
import hashlib
import json
import re
import subprocess
import sys
import urllib.parse
import urllib.request
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parent.parent
ANY = "0000000000000000"
DATA_EXT = {".bmp", ".txt", ".bin", ".png", ".cwav", ".bcwav", ".inv", ".json", ".lang", ".dat", ".cfg", ".ini"}
TITLE = re.compile(r"[0-9A-Fa-f]{16}")
BAD_NAME = re.compile(r'[\\:*?"<>|{}\x00-\x1f\x7f]|~[0-9]')
MAX_FILES = 256
LUMA = "Yota1430/MyLuma3DS"
STORE = "Yota1430/3gxStore"
APP_FILES = {"3dsx": ("3gxStore.3dsx", b"3DSX"), "cia": ("3gxStore.cia", b"\x20\x20\x00\x00")}
COMMON_NAME = re.compile(r"(default.*|plugin|cheat|reset|rng)\.3gx", re.I)
NOT_MAIN = re.compile(r"citra|debug|diagnos", re.I)

class Skip(Exception):
    pass

def check_dest(path):
    parts = path.split("/")
    if len(path.encode()) > 180 or any(p in ("", ".", "..") or p.endswith((".", " ")) or BAD_NAME.search(p) for p in parts):
        raise Skip(f"置けない場所: {path!r}")
    return path

def is_data(path):
    return PurePosixPath(path).suffix.lower() in DATA_EXT and not any(TITLE.fullmatch(p) for p in path.split("/"))

def folder_title(path):
    parts = path.split("/")
    for i in range(len(parts) - 2, -1, -1):
        if TITLE.fullmatch(parts[i]):
            return i
    return -1

def make_version(version, item, known, allow):
    pattern = re.compile(item.get("match", r"\.3gx$"), re.I)
    found = []
    for order, a in enumerate({**a, **known[a["url"]]["info"]} for a in version["assets"] if re.search(item.get("asset", ""), a["name"], re.I)):
        entries = [(None, a["plugin"], a.get("path") or a["name"])] if "plugin" in a else [(m, m["plugin"], m["name"]) for m in a["members"] if m.get("plugin")]
        for member, info, path in entries:
            name = path.split("/")[-1]
            if not pattern.search(name) or name.startswith("._"):
                continue
            if set(info["risk"]) - allow:
                continue
            in_zip = member is not None
            rank = (bool(NOT_MAIN.search(path)) or ("match" not in item and bool(NOT_MAIN.search(a["name"]))), in_zip != bool(item.get("zip")), order)
            found.append((rank, a, member, info, path))
    if not found:
        return None
    found.sort(key=lambda f: f[0])
    _, asset, member, info, path = found[0]

    sha = member["sha256"] if member else asset["sha256"]
    same = [f for f in found if f[1] is asset and (f[2]["sha256"] if f[2] else f[1]["sha256"]) == sha]
    titles = {"00040000" + t for t in info["targets"]}
    for f in same:
        at = folder_title(f[4])
        if at >= 0:
            titles.add(f[4].split("/")[at].upper())

    name = path.split("/")[-1]
    if COMMON_NAME.fullmatch(name):
        name = item["id"] + ".3gx"
    dest = "{title}/" + check_dest(name)
    label = version["date"] if version["version"].startswith("untagged-") else version["version"]
    out = {"version": label, "date": version["date"], "format": info["format"]}
    if version["prerelease"]:
        out["prerelease"] = True
    if member is None:
        out["files"] = [{"path": dest, "size": asset["size"], "sha256": asset["sha256"], "url": asset["url"]}]
        return out, titles

    def zipped(m, to):
        raw = bytes.fromhex(m["raw"])
        if m.get("twice"):
            raise Skip(f"zip の中に同じ名前が 2 つある: {m['name']}")
        entry = {"path": to, "size": m["size"], "sha256": m["sha256"], "archive": 0}
        try:
            entry["member"] = raw.decode("utf-8")
        except UnicodeDecodeError:
            entry["memberHex"] = raw.hex()
        return entry

    out["archives"] = [{"url": asset["url"], "size": asset["size"], "sha256": asset["sha256"]}]
    out["files"] = [zipped(member, dest)]
    if item.get("data"):
        at = folder_title(path)
        parts = path.split("/")
        own = "/".join(parts[:at + 1]) + "/" if at >= 0 else None
        shared = "/".join(parts[:at]) + "/" if at > 0 else None
        for m in asset["members"]:
            if m.get("plugin") or m["name"].split("/")[-1].startswith("."):
                continue
            if own and m["name"].startswith(own):
                rel, to = m["name"][len(own):], "{title}/"
            elif shared and shared.endswith("plugins/") and m["name"].startswith(shared):
                rel, to = m["name"][len(shared):], ""
            else:
                continue
            if not m["utf8"]:
                try:
                    rel = rel.encode("cp437").decode("cp932")
                except UnicodeError:
                    pass
            if m["size"] and is_data(rel) and ("/" in rel or to):
                out["files"].append(zipped(m, to + check_dest(rel)))
    if len(out["files"]) > MAX_FILES:
        raise Skip(f"ファイルが多すぎる ({len(out['files'])})")
    return out, titles

def plugin_names(url, assets):
    name = urllib.parse.unquote(url.split("/")[-1])
    if url not in assets:
        return [name]
    info = assets[url]["info"] or {}
    return [name] if "plugin" in info else [m["name"].split("/")[-1] for m in info.get("members", []) if m.get("plugin")]

def popularity(item, data):
    pattern = re.compile(item.get("match", ""), re.I)
    counts = [count for url, count in data.get("downloads", {}).items() if any(pattern.search(name) for name in plugin_names(url, data["assets"]))]
    return ({"downloads": sum(counts)} if counts else {}) | ({"stars": data["stars"]} if "stars" in data else {})

def github_items(games, notes, path):
    config = json.loads((ROOT / "github.json").read_text(encoding="utf-8"))
    index = {r.get("repo_key", r["repo"]).lower(): r for r in json.loads(gzip.decompress(path.read_bytes()))}
    for repo, option in config["repos"].items():
        data = index.get(repo.lower())
        for item in option["items"]:
            versions, seen, contents = [], set(), set()
            for v in data["versions"] if data and data.get("versions") else []:
                try:
                    made = make_version(v, item, data["assets"], set(option.get("allow", [])))
                except Skip as e:
                    notes.append(f"{item['id']} {v['version']}: {e}")
                    continue
                if made is None or made[0]["version"] in seen:
                    continue
                key = tuple(sorted((f["path"], f["sha256"]) for f in made[0]["files"]))
                if key in contents:
                    continue
                seen.add(made[0]["version"])
                contents.add(key)
                versions.append(made)
            if not versions:
                notes.append(f"{item['id']}: 載せられる版がない")
                continue
            versions.sort(key=lambda v: v[0]["date"], reverse=True)
            titles = item["titles"] or sorted(versions[0][1])
            unknown = [t for t in titles if t not in games]
            if unknown:
                notes.append(f"{item['id']}: ゲーム.json にない: {unknown}")
                titles = [t for t in titles if t in games]
            if not titles:
                notes.append(f"{item['id']}: 対応ゲームがわからない")
                continue
            for made, own in versions:
                own &= set(games)
                if titles != [ANY] and own and own & set(titles) and own & set(titles) != set(titles):
                    made["titles"] = [t for t in titles if t in own]
            if titles == [ANY]:
                for made, _ in versions:
                    made["files"] = [f for f in made["files"] if not f["path"].startswith("{title}/") or f["path"].endswith(".3gx")]
            yield {"id": item["id"], "name": item["name"], "reading": item["reading"], "author": data["owner"], "date": versions[0][0]["date"],
                   "description": item["description"], "source": f"https://github.com/{data['repo']}", **popularity(item, data),
                   "permission": "Downloaded directly from the author's GitHub.",
                   **({"caution": item["caution"]} if "caution" in item else {}),
                   "ja": item.get("ja", {}) | {"permission": "作者の GitHub から直接ダウンロードします。"}, "titles": titles, "versions": [v[0] for v in versions]}

def text_items(games):
    items = json.loads((ROOT / "texts.json").read_text(encoding="utf-8"))
    for item in items:
        missing = [t for t in item["titles"] if t not in games]
        if missing or not item["titles"] or ANY in item["titles"]:
            sys.exit(f"{item['id']}: 対応ゲームが正しくない: {missing}")
        if item["codes"] <= 0 or item["removed"] < 0 or item["size"] <= 0:
            sys.exit(f"{item['id']}: 数が正しくない")
    return items


def luma_release():
    done = subprocess.run(["gh", "api", f"repos/{LUMA}/releases/latest"], capture_output=True, text=True, encoding="utf-8")
    if done.returncode != 0:
        raise ValueError(f"MyLuma3DS のリリースを読めない: {done.stderr[:120]}")
    release = json.loads(done.stdout)
    asset = next(a for a in release["assets"] if a["name"] == "boot.firm")
    with urllib.request.urlopen(urllib.request.Request(asset["browser_download_url"], headers={"User-Agent": "3gx-catalog"}), timeout=60) as r:
        data = r.read(8 * 1024 * 1024 + 1)
    sha = hashlib.sha256(data).hexdigest()
    version = release["tag_name"]
    if len(data) != asset["size"] or asset["digest"] != f"sha256:{sha}" or data[:4] != b"FIRM" or version.encode() not in data:
        raise ValueError("MyLuma3DS の boot.firm が正しくない")
    return {"version": version, "date": release["published_at"][:10], "url": asset["browser_download_url"], "size": len(data), "sha256": sha}


def app_release():
    done = subprocess.run(["gh", "api", f"repos/{STORE}/releases/latest"], capture_output=True, text=True, encoding="utf-8")
    if "(HTTP 404)" in done.stderr:
        return None
    if done.returncode != 0:
        raise ValueError(f"3gx Store のリリースを読めない: {done.stderr[:120]}")
    release = json.loads(done.stdout)
    version = release["tag_name"].removeprefix("v")
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        raise ValueError(f"3gx Store の版が正しくない: {version}")
    files = {}
    for kind, (name, magic) in APP_FILES.items():
        asset = next((a for a in release["assets"] if a["name"] == name), None)
        if asset is None:
            raise ValueError(f"3gx Store のリリースに {name} がない")
        with urllib.request.urlopen(urllib.request.Request(asset["browser_download_url"], headers={"User-Agent": "3gx-catalog"}), timeout=60) as r:
            data = r.read(16 * 1024 * 1024 + 1)
        sha = hashlib.sha256(data).hexdigest()
        if len(data) != asset["size"] or asset["digest"] != f"sha256:{sha}" or not data.startswith(magic):
            raise ValueError(f"{name} が正しくない")
        files[kind] = {"url": asset["browser_download_url"], "size": len(data), "sha256": sha}
    return {"version": version, "date": release["published_at"][:10], "files": files}


def main():
    index, out, app_out = map(Path, sys.argv[1:4])
    games = json.loads((ROOT / "ゲーム.json").read_text(encoding="utf-8"))
    for title, game in games.items():
        icon = game.get("icon", {})
        if not re.fullmatch(r"[0-9A-F]{16}", title) or len(icon.get("text", "")) != 1 or not re.fullmatch(r"#[0-9a-f]{6}", icon.get("color", "")):
            sys.exit(f"ゲーム.json のタイトル ID かアイコンが正しくない: {title}")
    notes = []
    plugins = json.loads((ROOT / "hosted.json").read_text(encoding="utf-8"))
    for item in plugins:
        missing = [t for t in item["titles"] if t not in games]
        if missing:
            sys.exit(f"{item['id']}: ゲーム.json にない: {missing}")
    plugins += github_items(games, notes, index)
    texts = text_items(games)
    ids = [p["id"] for p in plugins + texts]
    if len(set(ids)) != len(ids) or not all(re.fullmatch(r"[a-z0-9-]+", i) for i in ids):
        sys.exit("id が重なっているか、正しくない")
    used = {t for p in plugins + texts for t in p["titles"]}
    catalog = {"schema": 2, "luma": luma_release(), "games": {t: games[t] for t in sorted(used, key=lambda t: (t == ANY, games[t]["name"].lower(), t))}, "plugins": [p for p in plugins if "caution" not in p], "cautious": [p for p in plugins if "caution" in p], "texts": texts}
    text = json.dumps(catalog, ensure_ascii=False, separators=(",", ":"))
    out.write_text(text, encoding="utf-8", newline="\n")
    app_out.write_text(json.dumps(app_release() or {}, separators=(",", ":")), encoding="utf-8", newline="\n")
    for n in notes:
        print("注意:", n)
    print(f"載せた: {len(plugins)} 件 / 版 {sum(len(p['versions']) for p in plugins)} / txt {len(texts)} / ゲーム {len(catalog['games'])} / {len(text.encode()) // 1024} KB")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
