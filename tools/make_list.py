import json
import re
import sys
from pathlib import Path

HEAD = """このアプリに載せている 3gx の一覧と、アプリが読むデータです。アプリは[最新のリリース](https://github.com/Yota1430/3gxStore/releases/latest)からダウンロードしてください。

- 3gx はそれぞれの作者のものです。
- GitHub の 3gx は、3DS が下の配布元から直接ダウンロードします。ここには置いていません。作者から個別の許可は取っていません。
- uploader.jp で配られていた 3gx とチートコードの txt は、ここに保存して配っています(uploader.jp は 2027年1月20日に全データを削除します)。ほとんどは作者の許可を確認できていません。
- txt からは、ほかの人をクラッシュさせる・操作する・キックするなどのコードを抜いています。
- **載せてほしくない作者の方は、[Issue](https://github.com/Yota1430/3gxStore/issues) か Discord (yota1430) でお知らせください。すぐに外します。**

---

The plugins listed in the app, and the data it reads. To get the app, open the [latest release](https://github.com/Yota1430/3gxStore/releases/latest).

- Each plugin belongs to its author.
- Plugins on GitHub are downloaded by the 3DS directly from the sources below. They are not hosted here. The authors have not been asked individually.
- Plugins and cheat code txt files that were shared on uploader.jp are saved and hosted here, because that site deletes all of its data on January 20, 2027. For most of them, the author's permission has not been confirmed.
- Codes that crash, control or kick other players have been removed from the txt files.
- **If you are an author and do not want your plugin listed, please open an [issue](https://github.com/Yota1430/3gxStore/issues) or message yota1430 on Discord. It will be removed promptly.**

---

| 3gx | 作者・配布者 / Author or publisher | 配布元 / Source |
|---|---|---|
"""
LIMIT = 120000


def safe(text):
    return re.sub(r"([\\`*_\[\]<>|#~])", r"\\\1", " ".join(text.split())).replace("@", "＠")


def label(plugin):
    japanese = plugin.get("ja", {}).get("name")
    mark = " (注意 / caution)" if "caution" in plugin else ""
    return safe(plugin["name"]) + (f" / {safe(japanese)}" if japanese else "") + mark


def main():
    catalog = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
    plugins = catalog["plugins"] + catalog.get("cautious", [])
    sources = {}
    for plugin in plugins:
        if not re.fullmatch(r"https://[A-Za-z0-9._~/%-]+", plugin["source"]):
            sys.exit(f"配布元が正しくない: {plugin['id']}: {plugin['source']}")
        sources.setdefault(plugin["source"], []).append(plugin)
    rows = sorted(sources.items(), key=lambda s: s[1][0]["name"].lower())
    text = HEAD + "".join(f"| {'<br>'.join(map(label, items))} | {safe(items[0]['author'])} | {source} |\n" for source, items in rows)
    if len(text) > LIMIT:
        sys.exit(f"一覧が長すぎる: {len(text)}")
    Path(sys.argv[2]).write_text(text, encoding="utf-8", newline="\n")
    print(f"一覧: 3gx {len(plugins)} 件 / 配布元 {len(rows)} か所 / {len(text)} 文字")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
