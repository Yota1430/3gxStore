# 3gxストア (3gx Store)

[English](#3gx-store-english)

3gx プラグインを探して入れる、ニンテンドー3DS 用のアプリです。

![ゲームの一覧・3gx の一覧・ダウンロード中の画面](images/ja.png)

**[載せている 3gx の一覧(作者と配布元)](https://github.com/Yota1430/3gxStore/releases/tag/catalog)**

3gx はそれぞれの作者のものです。載せてほしくない作者の方は、[Issue](https://github.com/Yota1430/3gxStore/issues) か Discord (yota1430) でお知らせください。すぐに外します。

- ゲームの一覧(本体にあるゲームは本物のアイコン)から選ぶか、ゲームタイトル・3gx の名前で検索できます
- 3gx を、新しい順か、ダウンロードの多い人気順で見られます。よくダウンロードされている 3gx には「人気」の印が付きます
- 最新の版も昔の版も入れられ、更新の内容を読んだり、まとめて更新したりできます
- QR コードで、作者のページを開いたり、載せてほしい 3gx をリクエストしたりできます
- チートコードの txt も入れられます。今の txt に追加するか、置きかえるかを選べます。前の txt は、名前を付けて残せます
- 入れた txt の名前変更・有効化・無効化・削除ができます
- txt の中のコードを、フォルダ分けのまま見たり、検索したり、1 行ずつ読んだりできます
- SD に置く前に、ファイルが壊れていないかを SHA-256 で確かめます
- SD の中の 3gx を全部一覧にして、名前変更・無効化・有効化・削除ができます
- このアプリで入れていない 3gx も、カタログにある版と中身が同じなら、新しい版に更新できます
- 気になる 3gx をお気に入りに入れて、まとめて見られます
- SD の中の 3gx に、SD を消す・`boot.firm` を書き換えるなどの危ない処理がないかを検査できます
- 注意がいる 3gx には「注意」の札が付き、入れる前に 2 回確認します
- 1 つのゲームに 3gx がいくつもあるとき、使うものを 1 つ選べます(公式の Luma3DS のとき)
- 3gx が動かないときに、原因を調べられます
- 古い形式の 3gx に必要な [MyLuma3DS](https://github.com/Yota1430/MyLuma3DS)(非公式の Luma3DS)に切り替えられます。今の `boot.firm` はバックアップとして残します
- ダウンロード中は、進み具合・速さ・残り時間が出ます
- 起動したときに、アプリの新しい版を確認してから、カタログを更新します(設定で別々にオフにできます)
- 英語と日本語、4 つのテーマがあります

## ダウンロード

[Releases](https://github.com/Yota1430/3gxStore/releases/latest) から最新の版をダウンロードしてください。Luma3DS を入れた 3DS が必要です。

- `3gxStore.cia`: FBI で入れます。HOME メニューに出ます
- `3gxStore.3dsx`: SD の `/3ds/` に置いて、Homebrew Launcher から起動します

どちらか 1 つで大丈夫です。次からは、アプリの中で更新できます。

## 3gx の配り方

ほとんどの 3gx は、3DS が配布元の GitHub から直接ダウンロードします。ここには置いていません。作者から個別の許可は取っていません。

uploader.jp で配られていた 3gx は、ここに保存して配っています。uploader.jp は 2027年1月20日に全データを削除するので、そのあとは手に入らなくなるためです。作者が二次配布を禁止しているとわかったものは載せていません。ほとんどは作者の許可を確認できていません。許可がわかっているものは、アプリの中の 3gx の説明に書いてあります。

**自分の 3gx や txt を載せてほしくない作者の方は、[Issue](https://github.com/Yota1430/3gxStore/issues) か Discord (yota1430) でお知らせください。すぐに外します。**

### チートコードの txt

uploader.jp で配られていたチートコードの txt も、同じ理由で保存して配っています。入れる場所は `/cheats/<タイトル ID>.txt` で、Rosalina のチートメニューか、3gx の Action Replay で使います。

- ほかの人をクラッシュさせる・操作する・キックするなどのコードは抜いています。名前や中身から探しているので、残っているかもしれません
- 文字の形式は UTF-8 にそろえています
- コードが多い txt は、Rosalina では途中までしか出ません
- 1 つずつのコードがゲームで動くかは確かめていません

### 更新と安全

新しい版が出ていないかは、GitHub Actions が 1 日に 1 回調べて、一覧を自動で更新します。

危ない処理がないかを自動で検査していますが、全部は見つけられません。1 つずつの動作や安全性は確かめていません。オンラインでチートを使うと、利用停止になったり、ほかの人の迷惑になったりします。

「人気」の印は、1,000 回以上ダウンロードされた 3gx に付きます。おすすめや、安全という意味ではありません。回数は、配布元の GitHub のリリースの合計です。100 回未満のものと、リリースで配られていないものは、回数を出しません。師匠3gx Release 1 は、元の配布ページに出ていた回数(20,926 回)です。

## ビルド

やり方は、下の英語の「Building」にあります。

## ライセンス

ソースコードは [MIT License](LICENSE) です。アプリで使っているソフトのライセンスは [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt) にあります。3gx はそれぞれの作者のもので、このライセンスには含まれません。スクリーンショットの中のゲームのアイコンは、それぞれの権利者のものです。

---

# 3gx Store (English)

A Nintendo 3DS homebrew app for finding and installing 3gx plugins.

![Game list, plugin list and download screen](images/en.png)

**[List of plugins (authors and sources)](https://github.com/Yota1430/3gxStore/releases/tag/catalog)**

Each plugin belongs to its author. If you are an author and do not want your plugin listed, please open an [issue](https://github.com/Yota1430/3gxStore/issues) or message yota1430 on Discord. It will be removed promptly.

- Browse by game (with the real icons of the games on your console), or search by game title or plugin name
- Sort plugins by newest or most popular. Widely downloaded plugins have a "Popular" badge
- Install the latest version or an older one, see what changed, and update everything at once
- Open the author's page or request a plugin from your phone with a QR code
- Install cheat code txt files too. Add them to the current txt or replace it. The previous txt is kept under a name you choose
- Rename, enable, disable or delete the txt files on the SD card
- Browse the codes in a txt by folder, search them, and read them line by line
- Every file is checked against its SHA-256 before it is placed on the SD card
- List every 3gx on the SD card, and rename, disable, enable or delete it
- Update plugins that you did not install with this app, if the file matches a version in the catalog
- Add plugins to your favorites and see them in one list
- Check the plugins on the SD card for risky code, such as wiping the SD card or replacing `boot.firm`
- Plugins that need care have a "Caution" badge, and the app asks twice before installing them
- Choose which plugin to use when a game has more than one (on official Luma3DS)
- Find out why a plugin does not work
- Optionally switch to [MyLuma3DS](https://github.com/Yota1430/MyLuma3DS), an unofficial build of Luma3DS that old-format plugins need. The current `boot.firm` is kept as a backup
- Progress bars with download speed and time left
- Checks for a new version of the app and then updates the catalog at startup. Each can be turned off in the settings
- English and Japanese, with four themes

## Download

Get the latest version from [Releases](https://github.com/Yota1430/3gxStore/releases/latest). You need a 3DS with Luma3DS.

- `3gxStore.cia`: install it with FBI. The app appears on the HOME Menu
- `3gxStore.3dsx`: put it in `/3ds/` on the SD card and start it from the Homebrew Launcher

You only need one of them. After that, the app can update itself.

## Where the plugins come from

Most plugins are downloaded by the 3DS directly from the GitHub pages where they are published. This project does not host those files, and the authors have not been asked individually.

Plugins that were shared on uploader.jp are saved and hosted here, because that site deletes all of its data on January 20, 2027 and they would no longer be available. Plugins whose authors are known to forbid redistribution are not included. For most of them, the author's permission has not been confirmed. Where permission is known, the plugin's page in the app says so.

**If you are the author of a plugin or txt file and do not want it here, please open an [issue](https://github.com/Yota1430/3gxStore/issues) or message yota1430 on Discord. It will be removed promptly.**

### Cheat code txt files

Cheat code txt files that were shared on uploader.jp are saved and hosted here for the same reason. They are installed to `/cheats/<title ID>.txt` and used from the Rosalina cheat menu or the Action Replay menu of a 3gx plugin.

- Codes that crash, control or kick other players have been removed. They were found by name and content, so some may remain
- All files are converted to UTF-8
- Rosalina shows only part of a txt that has too many codes
- The codes have not been individually tested in the games

### Updates and safety

Plugins are scanned automatically for risky code, but the scan cannot find everything. They have not been individually tested or checked for safety. Using cheats online can get you banned and spoils the game for others.

The "Popular" badge marks plugins with 1,000 or more downloads. It is not a recommendation, and it does not mean that a plugin is safe. The number is the total downloads of the plugin's GitHub releases. No number is shown below 100 downloads or when a plugin has no GitHub release. For Shisho 3gx Release 1, it is the number shown on its original download page (20,926).

## Building

You need devkitPro with `3ds-dev`, `3ds-curl`, `3ds-mbedtls` and `3ds-zlib`.

```sh
cd app
make
make cia BANNERTOOL=/path/to/bannertool
```

`make cia` also needs `makerom` and `bannertool`. The request screen only appears when `app/local.mk` sets `REQUEST_URL`.

## Catalog

The app reads `app.json` (its own latest version) and `catalog.json` from the `catalog` release. GitHub Actions looks for new versions once a day and updates it (`.github/workflows/catalog.yml`). If something looks wrong, the previous catalog is kept.

Game names are in `ゲーム.json`, the GitHub repositories are in `github.json`, the plugins hosted here are in `hosted.json`, and the cheat code txt files are in `texts.json`. To make the catalog by hand (needs a logged-in `gh`):

```sh
python tools/fetch_github.py index.json.gz
python tools/make_catalog.py index.json.gz catalog.json app.json
python tools/make_list.py catalog.json list.md
```

## License

The source code is under the [MIT License](LICENSE). The licenses of the software used by the app are in [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt). The plugins are not covered: each one belongs to its author. Game icons in the screenshots belong to their respective owners.
