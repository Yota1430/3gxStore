import json
import re
import sys
from pathlib import Path

MAX_SIZE = 4 * 1024 * 1024
SOURCES = ("https://github.com/", "https://raw.githubusercontent.com/")


def load(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))


def urls(plugin):
    for version in plugin["versions"]:
        for part in version["files"] + version.get("archives", []):
            if "url" in part:
                yield part["url"]


def lost(hosted, assets):
    have = {a["url"]: a for a in assets}
    for item in hosted:
        for version in item["versions"]:
            for part in version["files"] + version.get("archives", []):
                if "archive" in part:
                    continue
                asset = have.get(part["url"])
                if asset is None or asset["size"] != part["size"] or asset["digest"] != f"sha256:{part['sha256']}":
                    yield f"リリースにない、または中身が違う: {part['url']}"


def lost_texts(texts, assets):
    have = {a["url"]: a for a in assets}
    for item in texts:
        asset = have.get(item["url"])
        if asset is None or asset["size"] != item["size"] or asset["digest"] != f"sha256:{item['sha256']}":
            yield f"リリースにない、または中身が違う: {item['url']}"


def problems(old, new, old_app, new_app, hosted, texts, size):
    if size > MAX_SIZE:
        yield f"カタログが大きすぎる: {size}"
    before, after = {p["id"] for p in old["plugins"]}, {p["id"] for p in new["plugins"]}
    if len(after) < len(before) * 0.9:
        yield f"3gx が減りすぎ: {len(before)} -> {len(after)}: {sorted(before - after)}"
    count = lambda c: sum(len(p["versions"]) for p in c["plugins"])
    if count(new) < count(old) * 0.8:
        yield f"版が減りすぎ: {count(old)} -> {count(new)}"
    counted = lambda c: sum("downloads" in p for p in c["plugins"])
    if counted(new) < counted(old) * 0.8:
        yield f"回数のわかる 3gx が減りすぎ: {counted(old)} -> {counted(new)}"
    found = {p["id"]: p for p in new["plugins"] + new.get("cautious", [])}
    for item in hosted:
        if found.get(item["id"]) != item:
            yield f"こちらで配るものが違う: {item['id']}"
    if {p["id"] for p in new["plugins"]} & {p["id"] for p in new.get("cautious", [])}:
        yield "注意つきと普通の id が重なっている"
    for plugin in new["plugins"] + new.get("cautious", []):
        for key in ("downloads", "stars"):
            if type(plugin.get(key, 0)) is not int or plugin.get(key, 0) < 0:
                yield f"数が正しくない: {plugin['id']}: {key}: {plugin[key]}"
        for url in urls(plugin):
            if not url.startswith(SOURCES):
                yield f"使えない URL: {plugin['id']}: {url}"
    if new.get("texts") != texts:
        yield "txt の一覧が違う"
    for item in texts:
        if not item["url"].startswith(SOURCES):
            yield f"使えない URL: {item['id']}: {item['url']}"
    if old_app and not new_app:
        yield "3gx Store の版が消えた"
    if not re.fullmatch(r"v\d+\.\d+(\.\d+)?-yota\d+", new["luma"]["version"]):
        yield f"MyLuma3DS の版が違う: {new['luma']['version']}"


def main():
    before_dir, after_dir = Path(sys.argv[1]), Path(sys.argv[2])
    old, new = load(before_dir / "catalog.json"), load(after_dir / "catalog.json")
    old_app = load(before_dir / "app.json") if (before_dir / "app.json").exists() else {}
    new_app = load(after_dir / "app.json")
    hosted = load(Path(__file__).resolve().parent.parent / "hosted.json")
    texts = load(Path(__file__).resolve().parent.parent / "texts.json")
    bad = list(problems(old, new, old_app, new_app, hosted, texts, (after_dir / "catalog.json").stat().st_size))
    assets = load(after_dir / "assets.json")["assets"]
    bad += lost(hosted, assets)
    bad += lost_texts(texts, assets)
    for text in bad:
        print("だめ:", text)
    if bad:
        sys.exit(1)
    before = {p["id"]: p["versions"][0]["version"] for p in old["plugins"]}
    after = {p["id"]: p["versions"][0]["version"] for p in new["plugins"]}
    for i in sorted(before.keys() | after.keys()):
        if before.get(i) != after.get(i):
            print(f"{i}: {before.get(i, 'なし')} -> {after.get(i, 'なし')}")
    if old["luma"] != new["luma"]:
        print(f"MyLuma3DS: {old['luma']['version']} -> {new['luma']['version']}")
    if old_app != new_app:
        print(f"3gx Store: {new_app['version']}")
    print("検査: 合格")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
