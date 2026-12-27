#include "core/Strings.hpp"

namespace core
{
    namespace
    {
        struct Row
        {
            Str         id;
            const char  *en, *ja;
        };

        constexpr Row kTable[] = {
            { Str::AppName, "3gx Store", "3gxストア" },
            { Str::Notice, "Notice", "お知らせ" },
            { Str::Close, "Close", "閉じる" },
            { Str::Cancel, "Cancel", "やめる" },
            { Str::FooterCancel, "B: Cancel", "B: やめる" },
            { Str::FooterClose, "A: Close", "A: 閉じる" },
            { Str::FooterScroll, "Circle Pad: Scroll", "スライドパッド: 続きを読む" },
            { Str::FooterSelect, "A: Select  B: Back", "A: えらぶ　B: 戻る" },
            { Str::Current, "Current: {}", "今の設定: {}" },
            { Str::OldFormat, "Old format: requires MyLuma3DS", "古い形式: MyLuma3DS が必要" },
            { Str::PreRelease, "{} (Pre-release)", "{} (試験版)" },
            { Str::Quoted, "\"{}\"", "「{}」" },
            { Str::ListSeparator, ", ", "・" },
            { Str::MoreItems, "+{} more", "ほか {} 件" },
            { Str::GameOne, "{} game", "{} 本" },
            { Str::GameMany, "{} games", "{} 本" },
            { Str::PluginOne, "{} plugin", "{} 件" },
            { Str::PluginMany, "{} plugins", "{} 件" },
            { Str::VersionOne, "{} version", "{} 件" },
            { Str::VersionMany, "{} versions", "{} 件" },
            { Str::SummaryOne, "{} plugin", "3gx: {} 件" },
            { Str::SummaryMany, "{} plugins", "3gx: {} 件" },
            { Str::SupportsOne, "{} game", "{} タイトル" },
            { Str::SupportsMany, "{} games", "{} タイトル" },

            { Str::Sunday, "Sun", "日" },
            { Str::Monday, "Mon", "月" },
            { Str::Tuesday, "Tue", "火" },
            { Str::Wednesday, "Wed", "水" },
            { Str::Thursday, "Thu", "木" },
            { Str::Friday, "Fri", "金" },
            { Str::Saturday, "Sat", "土" },
            { Str::January, "Jan", "1" },
            { Str::February, "Feb", "2" },
            { Str::March, "Mar", "3" },
            { Str::April, "Apr", "4" },
            { Str::May, "May", "5" },
            { Str::June, "Jun", "6" },
            { Str::July, "Jul", "7" },
            { Str::August, "Aug", "8" },
            { Str::September, "Sep", "9" },
            { Str::October, "Oct", "10" },
            { Str::November, "Nov", "11" },
            { Str::December, "Dec", "12" },

            { Str::TabLocal, "On this console", "本体にあるゲーム" },
            { Str::TabAll, "All games", "すべてのゲーム" },
            { Str::TabInstalled, "Installed", "入れたもの" },
            { Str::TabSdCard, "SD card", "SDカード" },
            { Str::ShortLocal, "Console", "本体" },
            { Str::ShortAll, "All", "すべて" },
            { Str::ShortInstalled, "Installed", "入れたもの" },
            { Str::ShortSdCard, "SD card", "SDカード" },
            { Str::HomeOfflineFooter, "Showing the saved catalog", "前回のカタログを表示中" },
            { Str::HomeFooter, "A: Open  Y: Search  SELECT: Settings  START: Exit", "A: えらぶ  Y: 検索  SELECT: 設定  START: 終わる" },
            { Str::InstalledFooter, "A: Actions  X: Remove  B: Back", "A: 操作　X: 消す　B: 戻る" },
            { Str::InstalledVersion, "Version: {}", "版: {}" },
            { Str::UpdateAvailable, "Update available: {}", "更新あり: {}" },
            { Str::UpdateMark, "Update", "更新あり" },
            { Str::NothingInstalled, "Nothing installed yet.", "まだありません。" },
            { Str::NoCatalog, "No catalog.", "カタログがありません。" },
            { Str::Reload, "X: Reload", "X: 読み直す" },
            { Str::TitlesUnreadable, "Could not read the games on this console.", "本体のゲームを読めませんでした。" },
            { Str::NoSupportedGames, "No supported games on this console.", "対応するゲームが本体にありません。" },
            { Str::AllGamesHint, "R: All games", "R: すべてのゲーム" },

            { Str::PluginsFooter, "A: Details  B: Back", "A: くわしく　B: 戻る" },
            { Str::By, "By {}", "配布: {}" },
            { Str::SearchPlugins, "Search plugins", "検索: 3gx の名前" },
            { Str::SearchGames, "Search games", "検索: ゲームタイトル" },
            { Str::NoResults, "No results.", "見つかりませんでした。" },
            { Str::SearchHelp, "Matches titles and readings.", "ひらがなでも、漢字のタイトルが見つかります。" },
            { Str::SearchingPlugins, "Searching all plugins", "すべての 3gx から探します" },
            { Str::SearchingGames, "Searching all games", "すべてのゲームから探します" },
            { Str::GameTitle, "Game title", "ゲームタイトル" },
            { Str::PluginName, "Plugin name", "3gx の名前" },
            { Str::SearchPluginsFooter, "L/R: Switch  Y: Edit  A: Details  B: Back", "L/R: 切り替え　Y: 入力　A: くわしく　B: 戻る" },
            { Str::SearchGamesFooter, "L/R: Switch  Y: Edit  A: Open  B: Back", "L/R: 切り替え　Y: 入力　A: えらぶ　B: 戻る" },
            { Str::KeyboardSearch, "Search", "さがす" },

            { Str::DetailVersion, "Version: {}", "版: {}" },
            { Str::Author, "Author: {}", "作者: {}" },
            { Str::Source, "Source: {}", "配布元: {}" },
            { Str::Redistribution, "Redistribution: {}", "二次配布: {}" },
            { Str::InstallFor, "Install for", "入れるゲーム" },
            { Str::NoTargetFound, "No supported game found", "本体に対応するゲームなし" },
            { Str::TargetsUnknown, "Could not check console", "本体のゲームを確認できません" },
            { Str::DownloadInstall, "Download and install", "ダウンロードして入れる" },
            { Str::DetailFooter, "A: Install  B: Back  X: Version  Y: More", "A: 入れる　B: 戻る　X: 版　Y: ほか" },
            { Str::DetailFooterGames, "A: Install  B: Back  X: Version  Y: More", "A: 入れる　B: 戻る　X: 版　Y: ほか　上下: ゲーム" },
            { Str::ChooseVersion, "Choose version", "版をえらぶ" },

            { Str::Settings, "Settings", "設定" },
            { Str::SettingsFooter, "A: Change  B: Back", "A: 変える　B: 戻る" },
            { Str::LanguageLabel, "Language", "言語" },
            { Str::ThemeLabel, "Theme", "テーマ" },
            { Str::LanguageEnglish, "English", "English" },
            { Str::LanguageJapanese, "日本語", "日本語" },
            { Str::ChoiceFooter, "A: Save  B: Back", "A: 決定　B: 戻る" },
            { Str::ThemeBlack, "Black", "黒" },
            { Str::ThemeWhite, "White", "白" },
            { Str::ThemeBlue, "Blue", "青" },
            { Str::ThemePink, "Pink", "ピンク" },
            { Str::SampleNormal, "Normal text", "ふつうの文字" },
            { Str::SampleDim, "Dim text", "うすい文字" },
            { Str::SampleWarning, "Warning text", "注意の文字" },
            { Str::SampleSuccess, "Success text", "成功の文字" },
            { Str::CouldNotSave, "Could not save", "保存できませんでした" },
            { Str::AppStartLabel, "Update app at startup", "起動時にアプリを更新" },
            { Str::CatalogUpdateLabel, "Update catalog at startup", "起動時にカタログを更新" },
            { Str::On, "On", "オン" },
            { Str::Off, "Off", "オフ" },
            { Str::Credits, "Credits", "クレジット" },
            { Str::Contact, "Contact", "連絡先" },
            { Str::FooterBack, "B: Back", "B: 戻る" },

            { Str::LoadingCatalog, "Loading catalog", "カタログを読んでいます" },
            { Str::Canceled, "Canceled.", "やめました。" },
            { Str::CanceledShort, "Canceled", "やめました" },
            { Str::BadSchema, "This catalog format is not supported. Update the app.", "カタログの形式が違うため、読めません。アプリを新しくしてください。" },
            { Str::BadCatalog, "The catalog is damaged.", "カタログが壊れています。" },
            { Str::UsingSavedCatalog, "Using the saved catalog.", "前回のカタログを使います。" },
            { Str::CouldNotLoadCatalog, "Could not load the catalog.", "カタログを読めませんでした。" },
            { Str::CouldNotReloadCatalog, "Could not reload the catalog.", "カタログを読み直せませんでした。" },
            { Str::ShowingAllGames, "Could not read the games on this console. Showing all games.", "本体のゲームを読めませんでした。すべてのゲームを出します。" },
            { Str::RolledBack, "The last change was interrupted. The previous files were restored.", "前回は途中で止まったので、元に戻しました。" },
            { Str::RecordReset, "The install record was damaged and has been reset.", "入れたものの記録が壊れていたので、新しくしました。" },
            { Str::RecordUnreadable, "Could not read the app data on the SD card. Installing and removing are disabled.", "SD の記録を読めないので、入れる・消すはできません。" },
            { Str::NoJapaneseFont, "Japanese font not found.", "Japanese font not found." },

            { Str::FileOne, "{} file", "{} 件" },
            { Str::FileMany, "{} files", "{} 件" },
            { Str::FolderOne, "{} folder", "フォルダ {} 個" },
            { Str::FolderMany, "{} folders", "フォルダ {} 個" },
            { Str::Disabled, "Disabled", "無効" },
            { Str::Enabled, "Enabled", "有効" },
            { Str::FileSize, "Size: {}", "大きさ: {}" },
            { Str::InstalledAs, "Installed: {}", "入れたもの: {}" },
            { Str::NotInPlugins, "Not in the Luma plugins folder", "Luma の plugins フォルダの外" },
            { Str::NotLoadedHere, "Luma does not load plugins from here", "この場所の 3gx は Luma が読みません" },
            { Str::FileNotFound, "File not found", "ファイルがありません" },
            { Str::SdCardFooter, "A: Actions  X: Rescan  B: Back", "A: 操作　X: 調べ直す　B: 戻る" },
            { Str::UpdateScanFooter, "A: Select  X: Rescan  B: Back", "A: えらぶ　X: 調べ直す　B: 戻る" },
            { Str::NoFiles, "No plugins on the SD card.", "SD に 3gx はありません。" },
            { Str::ScanAgain, "X: Scan", "X: 調べる" },
            { Str::Scanning, "Scanning the SD card", "SD を調べています" },
            { Str::ScanCanceled, "The scan was canceled.", "調べるのをやめました。" },
            { Str::ScanIncomplete, "Some files may be missing from this list.", "一部のファイルは、一覧にないかもしれません。" },
            { Str::Actions, "Actions", "操作" },
            { Str::Details, "Details", "くわしく" },
            { Str::Rename, "Rename", "名前を変える" },
            { Str::Enable, "Enable", "有効にする" },
            { Str::Disable, "Disable", "無効にする" },
            { Str::Delete, "Delete", "削除" },
            { Str::Working, "Updating the file", "ファイルを変えています" },
            { Str::NewName, "New name", "新しい名前" },
            { Str::RenameDefault, "Luma only loads this file as default.3gx. It will stop loading under another name.", "この 3gx は default.3gx という名前のときだけ読まれます。名前を変えると、読まれなくなります。" },
            { Str::EnableOthers, "This game has other enabled plugins. Official Luma3DS loads only one.", "このゲームには、ほかにも有効な 3gx があります。公式の Luma3DS が読むのは 1 つだけです。" },
            { Str::MovedPlugin, "The renamed or disabled file will be replaced by the new one, enabled:", "名前を変えたか無効にしたファイルは消えて、新しいものが有効になります:" },
            { Str::DeleteQuestion, "Delete this file?", "削除しますか?" },
            { Str::DeleteOwned, "Installed by this app. Its data files will be removed too.", "このアプリで入れたものです。データのファイルも消えます。" },
            { Str::CannotUndo, "This cannot be undone.", "元に戻せません。" },
            { Str::Deleted, "Deleted", "削除しました" },
            { Str::CouldNotChange, "Could not change the file", "変えられませんでした" },
            { Str::FileChanged, "The file has changed. Check it and try again.", "ファイルが変わっています。確かめてください。" },
            { Str::FileExists, "A file with that name already exists:", "同じ名前のファイルがあります:" },
            { Str::BadName, "This name cannot be used.", "この名前は使えません。" },
            { Str::NameTooLong, "The name is too long.", "名前が長すぎます。" },
            { Str::ChangeFailed, "Could not write to the SD card. Nothing was changed.", "SD に書けませんでした。前の状態のままです。" },
            { Str::CheckingSd, "Checking the SD card", "SD を調べています" },
            { Str::CouldNotStart, "Could not start", "始められませんでした" },
            { Str::NoMemory, "Not enough memory.", "メモリが足りません。" },
            { Str::CouldNotInstall, "Could not install", "入れられませんでした" },
            { Str::CannotInstall, "Could not install", "入れられません" },
            { Str::BadPath, "The catalog has an invalid file path.", "カタログの置き場所が正しくありません。" },
            { Str::NoSpace, "Not enough free space on the SD card. ({} needed)", "SD の空きが足りません。({} 必要)" },
            { Str::ReplacesFile, "A plugin with the same file name exists. It will be replaced.", "同じ名前の 3gx があります。置きかえると、前のものは消えます。" },
            { Str::ReplacesNamed, "\"{}\" is installed here. It will be replaced.", "「{}」が入っています。置きかえると、前のものは消えます。" },
            { Str::OtherPlugins, "This game already has other plugins. Official Luma3DS loads only one.", "このゲームには、ほかの 3gx があります。公式の Luma3DS が読むのは 1 つだけです。" },
            { Str::Replace, "Replace", "置きかえて入れる" },
            { Str::Install, "Install", "入れる" },
            { Str::Downloading, "Downloading", "ダウンロード中" },
            { Str::DownloadNote, "Files are verified after download.", "終わったら、ファイルが壊れていないか確かめます。" },
            { Str::Extracting, "Verifying and extracting", "確かめて取り出しています" },
            { Str::Verifying, "Verifying", "確かめています" },
            { Str::Installing, "Installing", "入れています" },
            { Str::OpeningCatalog, "Opening catalog", "カタログを開いています" },
            { Str::Speed, "{}/s", "{}/秒" },
            { Str::SecondsLeft, "{} s left", "残り {} 秒" },
            { Str::MinutesLeft, "{} min left", "残り {} 分" },
            { Str::Canceling, "Canceling...", "やめています" },
            { Str::NothingChanged, "Nothing was installed.", "何も入れていません。" },
            { Str::Mismatch, "The file does not match the catalog. Nothing was installed.\nWait for a catalog update.", "ファイルがカタログと違います。何も入れていません。\nカタログが新しくなるのを待ってください。" },
            { Str::BadZip, "Could not extract the zip. Nothing was installed. ({})", "zip から取り出せませんでした。何も入れていません。({})" },
            { Str::Installed, "Installed", "入れました" },
            { Str::KeptExisting, "Kept your existing files:", "前からあるファイルを残しました。" },
            { Str::SameName, "A plugin with the same file name exists.", "同じ名前の 3gx があります。" },
            { Str::InstallFailed, "Could not write to the SD card. Nothing was changed.", "SD に置けませんでした。前の状態のままです。" },
            { Str::RollbackFailed, "Could not restore the previous files. Restart the app to try again.", "元に戻せませんでした。アプリを起動しなおすと、もう一度戻します。" },

            { Str::RemoveQuestion, "Remove this plugin?", "消しますか?" },
            { Str::RemoveNote, "Only files installed by this app are removed.", "このアプリが入れたファイルだけを消します。" },
            { Str::Remove, "Remove", "消す" },
            { Str::Removing, "Removing", "消しています" },
            { Str::Removed, "Removed", "消しました" },
            { Str::CouldNotRemove, "Could not remove", "消せませんでした" },
            { Str::KeptShared, "Kept (used by another plugin):", "ほかの 3gx が使うので残しました。" },
            { Str::KeptChanged, "Kept (changed since install):", "変更されているので残しました。" },
            { Str::FailedFiles, "Could not remove:", "消せなかったファイルがあります。" },
            { Str::RecordNotWritten, "Could not update the install record.", "SD の記録を書けませんでした。" },

            { Str::SdRead, "Could not read the SD card.", "SD を読めませんでした。" },
            { Str::SdWrite, "Could not write to the SD card.", "SD に書けませんでした。" },
            { Str::NetNotReady, "The network is not ready.", "通信の準備ができていません。" },
            { Str::NetSetupFailed, "Could not set up the network.", "通信の準備に失敗しました。" },
            { Str::NetSetupCode, "Could not set up the network. ({})", "通信の準備に失敗しました。({})" },
            { Str::NetConnect, "Could not connect. Check your Wi-Fi.", "つながりませんでした。Wi-Fi を確かめてください。" },
            { Str::NetTimeout, "The connection timed out.", "時間切れです。" },
            { Str::NetUntrusted, "Could not verify the server.", "接続先が本物か確認できませんでした。" },
            { Str::NetServer, "Server error. (HTTP {})", "サーバーのエラーです。(HTTP {})" },
            { Str::NetRedirect, "Redirected to a blocked address.", "使えない場所へ転送されました。" },
            { Str::NetLost, "The connection was lost.", "通信が切れました。" },
            { Str::NetBadUrl, "This URL is not allowed.", "使えない URL です。" },
            { Str::NetTooLarge, "The data is too large.", "データが大きすぎます。" },
            { Str::NetCode, " ({})", "({})" },

            { Str::LumaName, "MyLuma3DS", "MyLuma3DS" },
            { Str::LumaNotInstalled, "Not installed", "入っていません" },
            { Str::LumaUnknown, "Unknown", "不明" },
            { Str::LumaRunning, "Running: {}", "動作中: {}" },
            { Str::LumaCurrent, "Current: {}", "今の版: {}" },
            { Str::LumaNew, "New: {}", "新しい版: {}" },
            { Str::LumaBackup, "Backup: {}", "バックアップ: {}" },
            { Str::LumaAsk, "This plugin needs MyLuma3DS. Switch now?", "この 3gx には MyLuma3DS が必要です。切りかえますか?" },
            { Str::LumaAskUpdate, "This plugin needs a newer MyLuma3DS. Update now?", "この 3gx には新しい MyLuma3DS が必要です。更新しますか?" },
            { Str::LumaSwitch, "Switch to MyLuma3DS", "MyLuma3DS に切りかえる" },
            { Str::LumaUpdate, "Update", "更新する" },
            { Str::NotNow, "Not now", "あとで" },
            { Str::Later, "Later", "あとで" },
            { Str::LumaUnofficial, "MyLuma3DS is an unofficial build of Luma3DS.", "MyLuma3DS は非公式の Luma3DS です。" },
            { Str::LumaOlderBase, "It is based on an older version than your Luma3DS.", "今の Luma3DS より古い版をもとにしています。" },
            { Str::LumaKeepPower, "Do not turn the power off or remove the SD card.", "電源を切ったり、SD を抜いたりしないでください。" },
            { Str::LumaWillRestart, "The console will restart at the end.", "さいごに本体を再起動します。" },
            { Str::LumaChecking, "Checking Luma3DS", "Luma3DS を調べています" },
            { Str::LumaReplacing, "Replacing boot.firm", "boot.firm を入れかえています" },
            { Str::LumaRestoring, "Restoring boot.firm", "boot.firm を元に戻しています" },
            { Str::LumaDone, "MyLuma3DS installed", "MyLuma3DS を入れました" },
            { Str::LumaRestartToUse, "Restart the console to use it.", "再起動すると使えます。" },
            { Str::RestartNeeded, "Restart needed", "再起動が必要" },
            { Str::Restart, "Restart", "再起動" },
            { Str::Restarting, "Restarting", "再起動しています" },
            { Str::CouldNotRestart, "Could not restart", "再起動できませんでした" },
            { Str::RestartByHand, "Turn the console off and on again.", "電源を切って、入れなおしてください。" },
            { Str::LumaUpToDate, "There is no newer version.", "新しい版はありません。" },
            { Str::LumaRefused, "Could not switch", "切りかえられません" },
            { Str::LumaNotRunning, "Luma3DS is not running.", "Luma3DS が動いていません。" },
            { Str::LumaNotChecked, "Could not check the running Luma3DS.", "動いている Luma3DS を確認できませんでした。" },
            { Str::LumaNotFromSd, "Luma3DS was not started from boot.firm on the SD card.", "Luma3DS が SD の boot.firm から起動していません。" },
            { Str::LumaNoFirm, "boot.firm was not found on the SD card.", "SD に boot.firm がありません。" },
            { Str::LumaBadFirm, "boot.firm on the SD card is damaged or unreadable.", "SD の boot.firm が壊れているか、読めません。" },
            { Str::LumaOtherFirm, "boot.firm on the SD card is not Luma3DS.", "SD の boot.firm は Luma3DS ではありません。" },
            { Str::LumaNoRelease, "MyLuma3DS is not in the catalog.", "カタログに MyLuma3DS がありません。" },
            { Str::LumaLowBattery, "Charge the battery to {} or connect the charger.", "{} まで充電するか、充電器をつないでください。" },
            { Str::LumaNoBattery, "Could not read the battery level.", "電池の残りを読めませんでした。" },
            { Str::LumaNoBackup, "Could not make a backup name for boot.firm.", "boot.firm のバックアップの名前を作れませんでした。" },
            { Str::LumaBadFile, "The downloaded file is not valid.", "ダウンロードしたファイルが正しくありません。" },
            { Str::LumaChanged, "boot.firm has changed since the check.", "調べたあとに boot.firm が変わりました。" },
            { Str::LumaUntouched, "boot.firm was not changed.", "boot.firm は変えていません。" },
            { Str::LumaRestored, "Could not replace boot.firm. The original is in place.", "boot.firm を入れかえられませんでした。元の boot.firm のままです。" },
            { Str::LumaRestoreFailed, "Could not restore boot.firm. Do not turn the power off yet.", "boot.firm を元に戻せませんでした。まだ電源を切らないでください。" },
            { Str::LumaOnPc, "If trying again fails, open the SD card on a PC. If this file is there, delete boot.firm and rename this file to boot.firm:", "もう一度試してもだめなときは、PC で SD を開きます。次のファイルがあれば、boot.firm を消して、このファイルの名前を boot.firm に変えてください:" },
            { Str::TryAgain, "Try again", "もう一度試す" },

            { Str::TabRecent, "New plugins", "新着" },
            { Str::ShortRecent, "New/Top", "新着・人気" },
            { Str::AppUpdateLabel, "App update", "アプリの更新" },
            { Str::CheckingApp, "Checking for app updates", "アプリの更新を確認しています" },
            { Str::AppCheckFailed, "Could not check for updates", "更新を確認できませんでした" },
            { Str::AppNoFile, "This app's file was not found on the SD card. Update it by hand.", "SD にこのアプリのファイルが見つかりません。手で更新してください。" },
            { Str::AppRefused, "Could not update", "更新できませんでした" },
            { Str::AppUntouched, "The app was not changed.", "アプリは変えていません。" },
            { Str::AppDone, "App updated", "アプリを更新しました" },
            { Str::AppReopenToUse, "Start the app again to use it.", "起動しなおすと使えます。" },
            { Str::AppReopen, "Restart app", "起動しなおす" },
            { Str::AppExit, "Exit", "終わる" },
            { Str::AppRestoreFailed, "Could not restore the app file. Rename it on a PC:", "アプリのファイルを元に戻せませんでした。PC で名前を変えてください:" },
            { Str::AppOther, "The downloaded file is for another app.", "ダウンロードしたファイルは別のアプリのものです。" },
            { Str::AppInstallCode, "Could not install the cia. ({})", "cia を入れられませんでした。({})" },
            { Str::UpdateAll, "Update all", "全部更新" },
            { Str::BatchDone, "Update results", "更新の結果" },
            { Str::BatchUpdated, "Updated:", "更新した:" },
            { Str::BatchSkipped, "Skipped:", "飛ばした:" },
            { Str::BatchFailed, "Failed:", "失敗:" },
            { Str::BatchLeft, "Not updated:", "更新していない:" },
            { Str::SkipChanged, "The file was changed.", "ファイルが変えられています。" },
            { Str::SkipLuma, "Requires MyLuma3DS.", "MyLuma3DS が必要です。" },
            { Str::CheckingVersions, "Checking versions", "版を調べています" },
            { Str::More, "More", "ほか" },
            { Str::WhatsNew, "What's new", "更新の内容" },
            { Str::NotesLoading, "Loading release notes", "更新の内容を読んでいます" },
            { Str::NotesNone, "Nothing is written.", "書かれていません。" },
            { Str::NotesWait, "Too many requests. Wait a while.", "しばらく待ってください。" },
            { Str::NotesFailed, "Could not load", "読めませんでした" },
            { Str::SourceQr, "Source QR code", "配布元の QR コード" },
            { Str::RequestPlugin, "Request a 3gx", "3gx をリクエスト" },
            { Str::RequestNote, "Send a request from your phone.", "スマホから送れます。" },
            { Str::Replies, "Request replies", "リクエストの返事" },
            { Str::RepliesNote, "Read replies to your requests.", "送ったリクエストへの返事を見られます。" },
            { Str::RepliesLoading, "Checking for replies", "返事を確認しています" },
            { Str::RepliesNew, "Reply to your request", "リクエストへの返事が届きました" },
            { Str::RepliesNone, "No requests sent.", "送ったリクエストはありません。" },
            { Str::RepliesWaiting, "No reply yet.", "まだ返事はありません。" },
            { Str::BatchNoSpace, "Not enough free space on the SD card.", "SD の空きが足りません。" },
            { Str::Popular, "Popular", "人気" },
            { Str::Downloads, "Downloads: {}", "ダウンロード: {}回" },
            { Str::DownloadsShort, "{} DL", "{}回" },
            { Str::Stars, "GitHub stars: {}", "GitHub のスター: {}" },
            { Str::OrderNew, "Newest", "新しい順" },
            { Str::OrderPopular, "Most popular", "人気順" },
            { Str::OrderFavorites, "Favorites", "お気に入り" },
            { Str::TabPopular, "Popular plugins", "人気の 3gx" },
            { Str::AddFavorite, "Add to favorites", "お気に入りに追加" },
            { Str::RemoveFavorite, "Remove from favorites", "お気に入りから外す" },
            { Str::NoFavorites, "No favorites yet.", "お気に入りはまだありません。" },
            { Str::FavoritesHint, "Open a plugin and add it from More (Y).", "3gx をひらいて、「ほか」(Y) から追加できます。" },
            { Str::FavoritesFull, "There are too many favorites.", "お気に入りがいっぱいです。" },
            { Str::RecentFooter, "A: Open  X: Switch  Y: Search  SELECT: Settings", "A: えらぶ  X: 切り替え  Y: 検索  SELECT: 設定" },
            { Str::SdCheck, "Check 3gx on SD", "SDの3gxを検査" },
            { Str::SdChecking, "Checking", "検査中" },
            { Str::SdCheckCount, "Checked: {}", "調べた3gx: {}" },
            { Str::SdCheckFound, "Risky 3gx found", "危ない3gxがあります" },
            { Str::SdCheckNone, "Nothing found", "見つかりませんでした" },
            { Str::SdCheckUnread, "Could not read: {}", "読めなかった: {}" },
            { Str::SdCheckLimit, "A file not shown here may still be unsafe.", "出なかったものも、安全とは限りません。" },
            { Str::SdCheckAction, "You can disable or delete it in the SD card tab.", "SDカードのタブで無効化・削除できます。" },
            { Str::RiskPin, "May set a PIN lock on the system", "本体にPINロックをかける可能性" },
            { Str::RiskLumaConfig, "May change Luma3DS settings", "Luma3DSの設定を書き換える可能性" },
            { Str::RiskBoot, "May change boot files (boot.firm etc.)", "起動ファイル(boot.firmなど)を触る可能性" },
            { Str::RiskNand, "May touch the system memory (NAND)", "本体の内蔵メモリを触る可能性" },
            { Str::RiskWipe, "May delete folders on the SD card", "SDのフォルダを消す可能性" },
            { Str::RiskHidden, "Encrypted. It cannot be checked", "暗号化されていて調べられません" },
            { Str::CautionBadge, "Caution", "注意" },
            { Str::CautionNext, "Continue", "次へ" },
            { Str::CautionAgain, "Check again", "もう一度確認" },
            { Str::CautionSure, "It may not work or may cause trouble. Install anyway?", "動かない・不具合が出る可能性があります。入れますか？" },
            { Str::ChoosePlugin, "Choose plugin to use", "使う3gxをえらぶ" },
            { Str::ChooseOff, "None", "使わない" },
            { Str::ChooseNone, "There are no plugins for this game on the SD card.", "このゲームの3gxはSDにありません。" },
            { Str::PluginsChooseFooter, "A: Details  B: Back  X: Active plugin", "A: くわしく　B: 戻る　X: 使う3gx" },
            { Str::Diagnose, "Fix a plugin that won't start", "3gxが動かないときの診断" },
            { Str::DiagnoseFound, "Possible causes found", "原因かもしれないもの" },
            { Str::DiagnoseNone, "No cause found", "原因は見つかりませんでした" },
            { Str::DiagnoseVersion, "The plugin may be for another game version or region.", "ゲームの更新データの版や地域が、3gxと合っていないかもしれません。" },
            { Str::DiagnoseMore, "For more, choose a plugin in the SD card tab.", "SDカードのタブで3gxをえらぶと、1つずつくわしく調べられます。" },
            { Str::LoaderOff, "The plugin loader is off. Open the Rosalina menu (L + Down + SELECT) and turn on Plugin Loader.", "プラグインローダーがオフです。Rosalinaメニュー(L+下+SELECT)でPlugin Loaderをオンにしてください。" },
            { Str::LoaderMissing, "This Luma3DS cannot load plugins. Update it.", "このLuma3DSは3gxを読めません。新しい版にしてください。" },
            { Str::TroubleDisabled, "It is disabled", "無効になっています" },
            { Str::TroubleExtension, "The file name must end with .3gx in lower case", "ファイル名の終わりを小文字の.3gxにしてください" },
            { Str::TroubleShortName, "The file name is too short. Use 2 or more letters", "ファイル名が短すぎます。2文字以上にしてください" },
            { Str::TroubleLetters, "The file name has non-English letters. Luma may not load it", "ファイル名に日本語などがあり、読まれないことがあります。英数字にしてください" },
            { Str::TroubleUnreadable, "The file cannot be read", "ファイルを読めません" },
            { Str::TroubleNotPlugin, "This is not a 3gx file", "3gxのファイルではありません" },
            { Str::TroubleDamaged, "The file is damaged. Install it again", "ファイルが壊れています。入れなおしてください" },
            { Str::TroubleNewFormat, "New format: update Luma3DS", "新しい形式: Luma3DSの更新が必要" },
            { Str::TroubleEmulator, "It is for emulators only", "エミュレーター専用です" },
            { Str::TroubleWrongGame, "It is not made for this game", "このゲーム用の3gxではありません" },
            { Str::TroubleNoGame, "This game was not found on the console. Check the region", "このゲームが本体に見つかりません。地域(日本版など)を確かめてください" },
            { Str::TroubleSeveral, "This game has several enabled plugins. Official Luma3DS loads only one", "有効な3gxが2つ以上あります。公式のLuma3DSが読むのは1つだけです" },
            { Str::TroubleTooLarge, "It may be too large for official Luma3DS", "公式のLuma3DSには大きすぎるかもしれません" },

            { Str::TabPlugins, "3gx", "3gx" },
            { Str::TabCheats, "Codes (txt)", "コード(txt)" },
            { Str::PluginsTabsFooter, "A: Details  B: Back  L/R: Switch", "A: くわしく　B: 戻る　L/R: 切り替え" },
            { Str::SummaryTexts, "{} txt", "txt: {} 件" },
            { Str::TextOne, "{} txt", "txt {} 件" },
            { Str::TextMany, "{} txt", "txt {} 件" },
            { Str::CodeOne, "{} code", "{} コード" },
            { Str::CodeMany, "{} codes", "{} コード" },
            { Str::CodeNoName, "(No name)", "(名前なし)" },
            { Str::CodeLineOne, "{} line", "{} 行" },
            { Str::CodeLineMany, "{} lines", "{} 行" },
            { Str::CodeSearchHint, "Name, note or address", "名前・説明・アドレス" },
            { Str::CodesFooter, "A: Open  Y: Search  B: Back", "A: ひらく　Y: 検索　B: 戻る" },
            { Str::CodeSearchFooter, "A: Open  Y: Edit  B: End search", "A: ひらく　Y: 入力　B: 検索をやめる" },
            { Str::CheatRemoved, "{} codes that harm other players were taken out.", "ほかの人に迷惑がかかるコードを {} 個抜いてあります。" },
            { Str::CheatOnline, "Using codes online can get you banned.", "オンラインで使うと、利用停止になることがあります。" },
            { Str::CheatShowCodes, "Show codes", "コードを見る" },
            { Str::CheatAdd, "Add to the current txt", "今のtxtに追加する" },
            { Str::CheatKeptAs, "The current txt is kept, disabled, as \"{}\".", "今のtxtは「{}」という名前で、無効にして残します。" },
            { Str::CheatKeptName, "Change the name to keep", "残すtxtの名前を変える" },
            { Str::CheatCurrent, "Current txt", "今のtxt" },
            { Str::CheatNone, "No txt", "txtはありません" },
            { Str::CheatNotUtf8, "Not UTF-8, so codes cannot be added", "文字の形式が違うため、追加できません" },
            { Str::CheatAlready, "Already in the current txt", "もう入っています" },
            { Str::CheatHowTo, "Turn codes on in Rosalina's cheat menu, or in Action Replay of a 3gx.", "Rosalina のチートメニューか、3gx の Action Replay でオンにします。" },
            { Str::CheatTooMany, "There are too many codes for Rosalina. It shows only the first part.", "コードが多いため、Rosalina には途中までしか出ません。" },
            { Str::CheatLumaFirst, "Rosalina reads this file instead:", "Rosalina では、このファイルが先に使われます。" },
            { Str::CheatManage, "Manage cheat txt files", "チートコードのtxtの管理" },
            { Str::CheatManageNote, "Rename, enable, disable or delete the cheat txt files of each game.", "ゲームごとに、txtの名前変更・有効・無効・削除ができます。" },
            { Str::CheatManaged, "Manage txt", "txtの管理" },
            { Str::CheatOneActive, "Only one txt can be enabled for each game.", "有効にできるtxtは、1つのゲームに1つです。" },
            { Str::CheatNameTaken, "A txt with this name already exists.", "同じ名前のtxtがあります。" },
            { Str::CheatGetFailed, "Could not download", "ダウンロードできませんでした" },
            { Str::CheatTooLarge, "The txt is too large.", "txt が大きすぎます。" },
            { Str::CheatRestoreFailed, "Could not put the previous txt back. It is in the list, disabled.", "前のtxtを元に戻せませんでした。無効のtxtとして残っています。" },
        };

        constexpr int countHoles(const char *text)
        {
            int count = 0;

            for (; *text != '\0'; text++)
                count += text[0] == '{' && text[1] == '}' ? 1 : 0;
            return count;
        }

        constexpr bool isTableRight()
        {
            size_t index = 0;

            for (const Row &row : kTable)
            {
                if (static_cast<size_t>(row.id) != index++ || row.en == nullptr || row.ja == nullptr || row.en[0] == '\0' || row.ja[0] == '\0')
                    return false;
                if (countHoles(row.en) != countHoles(row.ja) || countHoles(row.en) > 1)
                    return false;
            }
            return index == static_cast<size_t>(Str::Count);
        }
        static_assert(isTableRight(), "kTable must have every Str in order, in both languages, with the same {}");

        Language g_language = Language::English;
    }

    void        setLanguage(Language language) { g_language = language; }
    Language    language() { return g_language; }

    std::string tr(Str id, Language language)
    {
        const Row &row = kTable[static_cast<size_t>(id)];

        return language == Language::Japanese ? row.ja : row.en;
    }

    std::string tr(Str id) { return tr(id, g_language); }

    std::string fill(Str id, std::string_view value)
    {
        std::string     text = tr(id);
        const size_t    hole = text.find("{}");

        return hole == std::string::npos ? text : text.replace(hole, 2, value);
    }

    std::string countText(size_t count, Str one, Str many)
    {
        return fill(count == 1 ? one : many, std::to_string(count));
    }

    std::string shortCount(uint32_t count)
    {
        struct Unit
        {
            uint32_t    size;
            const char  *name;
        };
        static constexpr Unit   kUnits[kLanguageCount][2] = { { { 1000000, "M" }, { 1000, "K" } }, { { 100000000, "億" }, { 10000, "万" } } };
        uint32_t                digit = 1;

        while (count / digit >= 100)
            digit *= 10;
        count -= count % digit;
        for (const Unit &unit : kUnits[static_cast<size_t>(g_language)])
            if (count >= unit.size)
            {
                const uint32_t tenths = count % unit.size / (unit.size / 10);

                return std::to_string(count / unit.size) + (tenths == 0 ? "" : "." + std::to_string(tenths)) + unit.name;
            }

        std::string text = std::to_string(count);

        if (text.size() > 3)
            text.insert(text.size() - 3, 1, ',');
        return text;
    }
}
