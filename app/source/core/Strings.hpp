#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace core
{
    enum class Language : uint8_t { English, Japanese };

    constexpr size_t kLanguageCount = 2;

    enum class Str : uint16_t
    {
        AppName, Notice, Close, Cancel, FooterCancel, FooterClose, FooterScroll, FooterSelect,
        Current, OldFormat, PreRelease, Quoted, ListSeparator, MoreItems,
        GameOne, GameMany, PluginOne, PluginMany, VersionOne, VersionMany,
        SummaryOne, SummaryMany, SupportsOne, SupportsMany,
        Sunday, Monday, Tuesday, Wednesday, Thursday, Friday, Saturday,
        January, February, March, April, May, June, July, August, September, October, November, December,
        TabLocal, TabAll, TabInstalled, TabSdCard, ShortLocal, ShortAll, ShortInstalled, ShortSdCard, HomeOfflineFooter, HomeFooter, InstalledFooter,
        InstalledVersion, UpdateAvailable, UpdateMark, NothingInstalled, NoCatalog, Reload,
        TitlesUnreadable, NoSupportedGames, AllGamesHint,
        PluginsFooter, By, SearchPlugins, SearchGames, NoResults, SearchHelp, SearchingPlugins, SearchingGames,
        GameTitle, PluginName, SearchPluginsFooter, SearchGamesFooter, KeyboardSearch,
        DetailVersion, Author, Source, Redistribution, InstallFor, NoTargetFound, TargetsUnknown,
        DownloadInstall, DetailFooter, DetailFooterGames, ChooseVersion,
        Settings, SettingsFooter, LanguageLabel, ThemeLabel, LanguageEnglish, LanguageJapanese, ChoiceFooter,
        ThemeBlack, ThemeWhite, ThemeBlue, ThemePink, SampleNormal, SampleDim, SampleWarning, SampleSuccess, CouldNotSave,
        AppStartLabel, CatalogUpdateLabel, On, Off, Credits, Contact, FooterBack,
        LoadingCatalog, Canceled, CanceledShort, BadSchema, BadCatalog, UsingSavedCatalog, CouldNotLoadCatalog, CouldNotReloadCatalog,
        ShowingAllGames, RolledBack, RecordReset, RecordUnreadable, NoJapaneseFont,
        FileOne, FileMany, FolderOne, FolderMany, Disabled, Enabled, FileSize, InstalledAs, NotInPlugins, NotLoadedHere, FileNotFound,
        SdCardFooter, UpdateScanFooter, NoFiles, ScanAgain, Scanning, ScanCanceled, ScanIncomplete,
        Actions, Details, Rename, Enable, Disable, Delete, Working, NewName,
        RenameDefault, EnableOthers, MovedPlugin, DeleteQuestion, DeleteOwned, CannotUndo, Deleted,
        CouldNotChange, FileChanged, FileExists, BadName, NameTooLong, ChangeFailed,
        CheckingSd, CouldNotStart, NoMemory, CouldNotInstall, CannotInstall, BadPath, NoSpace, ReplacesFile, ReplacesNamed, OtherPlugins,
        Replace, Install, Downloading, DownloadNote, Extracting, Verifying, Installing, OpeningCatalog, Speed, SecondsLeft, MinutesLeft, Canceling, NothingChanged, Mismatch, BadZip,
        Installed, KeptExisting, SameName, InstallFailed, RollbackFailed,
        RemoveQuestion, RemoveNote, Remove, Removing, Removed, CouldNotRemove, KeptShared, KeptChanged, FailedFiles, RecordNotWritten,
        SdRead, SdWrite, NetNotReady, NetSetupFailed, NetSetupCode, NetConnect, NetTimeout, NetUntrusted, NetServer,
        NetRedirect, NetLost, NetBadUrl, NetTooLarge, NetCode,
        LumaName, LumaNotInstalled, LumaUnknown, LumaRunning, LumaCurrent, LumaNew, LumaBackup, LumaAsk, LumaAskUpdate,
        LumaSwitch, LumaUpdate, NotNow, Later, LumaUnofficial, LumaOlderBase, LumaKeepPower, LumaWillRestart, LumaChecking,
        LumaReplacing, LumaRestoring, LumaDone, LumaRestartToUse, RestartNeeded, Restart, Restarting, CouldNotRestart,
        RestartByHand, LumaUpToDate, LumaRefused, LumaNotRunning, LumaNotChecked, LumaNotFromSd, LumaNoFirm, LumaBadFirm,
        LumaOtherFirm, LumaNoRelease, LumaLowBattery, LumaNoBattery, LumaNoBackup, LumaBadFile, LumaChanged, LumaUntouched,
        LumaRestored, LumaRestoreFailed, LumaOnPc, TryAgain,
        TabRecent, ShortRecent, AppUpdateLabel, CheckingApp, AppCheckFailed, AppNoFile, AppRefused, AppUntouched, AppDone,
        AppReopenToUse, AppReopen, AppExit, AppRestoreFailed, AppOther, AppInstallCode, UpdateAll,
        BatchDone, BatchUpdated, BatchSkipped, BatchFailed, BatchLeft, SkipChanged,
        SkipLuma, CheckingVersions, More, WhatsNew, NotesLoading, NotesNone, NotesWait, NotesFailed,
        SourceQr, RequestPlugin, RequestNote, Replies, RepliesNote, RepliesLoading, RepliesNew, RepliesNone, RepliesWaiting, BatchNoSpace,
        Popular, Downloads, DownloadsShort, Stars, OrderNew, OrderPopular, OrderFavorites, TabPopular, AddFavorite, RemoveFavorite, NoFavorites, FavoritesHint, FavoritesFull, RecentFooter,
        SdCheck, SdChecking, SdCheckCount, SdCheckFound, SdCheckNone, SdCheckUnread, SdCheckLimit, SdCheckAction,
        RiskPin, RiskLumaConfig, RiskBoot, RiskNand, RiskWipe, RiskHidden, CautionBadge, CautionNext, CautionAgain, CautionSure,
        ChoosePlugin, ChooseOff, ChooseNone, PluginsChooseFooter,
        Diagnose, DiagnoseFound, DiagnoseNone, DiagnoseVersion, DiagnoseMore, LoaderOff, LoaderMissing,
        TroubleDisabled, TroubleExtension, TroubleShortName, TroubleLetters, TroubleUnreadable, TroubleNotPlugin, TroubleDamaged, TroubleNewFormat,
        TroubleEmulator, TroubleWrongGame, TroubleNoGame, TroubleSeveral, TroubleTooLarge,
        TabPlugins, TabCheats, PluginsTabsFooter, SummaryTexts, TextOne, TextMany, CodeOne, CodeMany, CodeNoName, CodeLineOne, CodeLineMany, CodeSearchHint, CodesFooter, CodeSearchFooter,
        CheatRemoved, CheatOnline, CheatShowCodes, CheatAdd, CheatKeptAs, CheatKeptName, CheatCurrent, CheatNone, CheatNotUtf8, CheatAlready,
        CheatHowTo, CheatTooMany, CheatLumaFirst, CheatManage, CheatManageNote, CheatManaged, CheatOneActive, CheatNameTaken,
        CheatGetFailed, CheatTooLarge, CheatRestoreFailed,
        Count,
    };

    void        setLanguage(Language language);
    Language    language();

    std::string tr(Str id);
    std::string tr(Str id, Language language);
    std::string fill(Str id, std::string_view value);
    std::string countText(size_t count, Str one, Str many);
    std::string shortCount(uint32_t count);
}
