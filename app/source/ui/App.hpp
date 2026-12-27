#pragma once
#include "core/BatchUpdate.hpp"
#include "core/Catalog.hpp"
#include "core/CheatText.hpp"
#include "core/Diagnosis.hpp"
#include "core/Favorites.hpp"
#include "core/Installer.hpp"
#include "core/Navigation.hpp"
#include "core/PluginFile.hpp"
#include "core/Replies.hpp"
#include "core/RiskScan.hpp"
#include "core/QrCode.hpp"
#include "core/SelfUpdate.hpp"
#include "core/Settings.hpp"
#include "platform/Luma.hpp"
#include "platform/Network.hpp"
#include "platform/SdFileSystem.hpp"
#include "platform/System.hpp"
#include "ui/Canvas.hpp"
#include "ui/ListView.hpp"

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace ui
{
    constexpr float kTabHeight = 30, kOrderHeight = 28, kMoreX = 236;
    constexpr int   kTabCount = 5, kDialogLines = 9, kDetailLines = 9;

    class App
    {
    public:
        App();
        bool    init(const std::string &path);
        void    run();
        void    exit();

    private:
        enum class Screen { Home, Plugins, Search, Detail, Versions, Settings, Languages, Themes, Switch, Actions, More, Qr, Choose, Cheat, Codes, CodeText, PlaceCheat, CheatGames, ManageCheats, CheatActions };
        enum class SettingRow { Language, Theme, AppStart, CatalogUpdate, AppUpdate, Luma, SdCheck, Diagnose, Request, Replies, Credits };
        enum class Tab { Local, All, Recent, Installed, SdCard };
        enum class Order { Newest, Popular, Favorites };
        enum class MoreRow { Favorite, Notes, Source, Versions };
        enum class PlaceWay { Add, Replace, Name, Cancel };
        enum class CheatAction { Codes, Enable, Disable, Rename, Delete };
        enum class Action { Update, Details, Rename, Enable, Disable, Choose, Diagnose, Delete, Remove };

        struct Line
        {
            std::string text;
            Color       color;
            float       scale;
        };
        struct Article
        {
            std::vector<Line>   lines;
            int                 first = 0;
        };
        struct Dialog
        {
            bool                    open = false;
            std::string             title;
            Color                   titleColor = Color::Ink;
            Article                 body;
            std::string             accept, cancel;
            std::function<void()>   onAccept;
            core::DialogButton      focus = core::DialogButton::Accept;
        };
        struct FileTarget
        {
            bool        isEntry = false;
            bool        isFound = false;
            std::string id, titleId;
            std::string path;
            uint32_t    size = 0;
        };
        struct CurrentCheats
        {
            bool        exists = false, isReadable = false, isHidden = false;
            uint32_t    size = 0;
            size_t      codes = 0;
            std::string name;
        };
        struct CheatGameRow
        {
            core::Game  game;
            size_t      count = 0;
        };
        struct Busy
        {
            bool                    active = false;
            bool                    canCancel = false;
            bool                    isVisible = false;
            std::string             title, note;
            core::Str               label = core::Str::AppName;
            uint64_t                since = 0;
            std::function<void()>   after;
            bool                    isScan = false;
            bool                    isLocked = false;
            bool                    isBatch = false;
        };

        void    readInput();
        void    update();
        void    updateHome();
        void    updatePlugins();
        void    updateSearch();
        void    updateDetail();
        void    updateVersions();
        void    updateSettings();
        void    updateLanguages();
        void    updateThemes();
        void    updateActions();
        void    updateMore();
        void    updateQr();
        void    updateChoose();
        void    updateCheatList();
        void    updateCheat();
        void    updateCodes();
        void    updateCodeText();
        void    updatePlaceCheat();
        void    updateManage();
        void    updateCheatGames();
        void    updateCheatActions();
        void    updateDialog();
        void    updateBusy();

        void    startJob(Busy busy, std::function<void()> job);
        void    loadCatalog(bool isManual);
        bool    readSavedCatalog();
        void    finishCatalog();
        void    rescanTitles();
        void    selectTab(Tab tab);
        void    listRecent();
        void    setOrder(Order order);
        std::vector<Order> orders() const;
        size_t  currentOrder() const;
        bool    canSort() const { return _tab == Tab::Recent && !_catalog.plugins.empty(); }
        void    toggleFavorite();
        std::string starredName(const core::Plugin &plugin) const;
        void    openGame(size_t game);
        void    openDetail(size_t plugin, const std::string &titleId);
        void    openRecent(const core::RecentItem &item);
        void    selectVersion(size_t version, const std::string &titleId);
        void    openVersions();
        void    openSettings();
        void    openLanguages();
        void    openThemes();
        void    openSwitch(core::Str title, bool core::Settings::*value);
        void    updateSwitch();
        void    saveSettings();
        void    askSearchText();
        void    refreshSearch();
        void    beginInstall();
        void    askCaution(int step);
        void    planInstall();
        platform::NetResult downloadAll();
        platform::NetResult unpackAll();
        platform::NetResult unpack(size_t archive);
        void    runInstall(bool allowReplace);
        void    finishInstall();
        void    askRemove(const core::InstalledEntry &entry);
        void    runRemove(const std::string &id, const std::string &titleId, const std::string &name);
        void    showRemoval(const std::string &name);
        void    startScan();
        void    startSdCheck();
        void    showSdCheck();
        void    startDiagnosis(const std::string &path);
        void    showDiagnosis(bool isSingle);
        const core::CheatEntry &shownCheat() const;
        size_t  manageRows() const;
        size_t  slotCount() const { return _cheatBackups.size() + (_currentCheats.exists ? 1 : 0); }
        const core::CheatBackup *shownSlot() const;
        std::string slotTitle(const core::CheatBackup *slot) const;
        std::string keptName(PlaceWay way) const;
        PlaceWay    shownWay() const;
        size_t  cheatRows() const { return _tab == Tab::SdCard ? 1 : 0; }
        size_t  headRows() const { return updateRows() + cheatRows(); }
        bool    isCheatRow(size_t index) const { return cheatRows() != 0 && index == updateRows(); }
        void    openCheatGames();
        bool    listCheatGames();
        void    selectSlot(const std::string &name, bool isCurrent);
        void    closeManage();
        void    openCheatActions();
        void    askSlotName();
        void    askKeptName();
        bool    enterCheatName(std::string &name);
        void    refreshCheats();
        void    showCheatTab(bool isCheats);
        void    openCheat(size_t index);
        void    fetchCheat(std::function<void()> after);
        void    placeCheat();
        void    writeCheat(bool isAdded);
        void    openManage(const std::string &titleId);
        void    changeCheats(std::function<core::CheatStatus(const std::string &)> change, const std::string &name, bool isCurrent);
        void    openCodes(const std::string &title, const std::string &text);
        void    layoutCode();
        void    showCodeRows(std::vector<core::CheatRow> rows, int selected = 0);
        void    showFolder(size_t folder, size_t from = 0);
        void    askCodeSearch();
        void    endCodeSearch();
        void    closeCodes();
        void    openCodeText(const core::CheatCode &code);
        std::string folderText(size_t folder) const;
        std::string rowName(const core::CheatRow &row) const;
        bool    canChoose() const;
        void    openChoose(const std::string &titleId);
        void    runChoose(const std::string &path);
        std::string choiceName(const core::FoundPlugin &plugin) const;
        int     enabledChoices() const;
        size_t  currentChoice() const;
        const std::vector<core::KnownHash> &knownHashes();
        const core::KnownFile *knownFile(const std::string &path) const;
        const core::BatchItem *fileUpdate(const std::string &path) const;
        const core::BatchItem *targetUpdate() const;
        void    syncScan(const std::string &folder);
        void    selectFile(const std::string &path);
        void    openActions(const FileTarget &target);
        void    closeActions();
        void    askRename();
        void    enterNewName();
        void    askEnable();
        void    askDelete();
        void    runMove(const std::string &to);
        void    runDelete(bool isOwned);
        void    showFileError(core::FileStatus status, const std::string &path);
        static std::string requestPage();
        std::string requestUrl() const;
        void    openRequest();
        void    loadReplies(bool isManual);
        void    showReplies(bool isManual);
        std::string notesUrl() const;
        void    openMore();
        void    loadNotes();
        void    showNotes();
        void    openQr(const std::string &title, const std::string &url);
        bool    hasAppUpdate() const;
        bool    canUpdateApp() const;
        std::string appState() const;
        std::vector<std::pair<std::string, Color>> appLines() const;
        void    prepareApp();
        void    checkApp(bool isManual);
        void    finishCheck(bool isManual);
        void    openAppUpdate();
        void    downloadApp();
        void    replaceApp();
        void    finishApp();
        void    showAppDone();
        void    askUpdate(const std::vector<core::BatchItem> &items, const std::string &title);
        void    runUpdate(const std::string &title);
        void    finishUpdateAll();
        std::string batchName(const core::BatchItem &item) const;
        std::string batchReason(const core::BatchResult &result) const;
        size_t  updateRows() const { return _updates.empty() ? 0 : 1; }
        void    openLuma();
        void    checkLuma();
        core::LumaPlan  lumaPlan() const;
        std::string     lumaState() const;
        void    showLuma();
        void    refuseLuma(core::LumaPlan plan);
        void    downloadLuma();
        void    replaceLuma();
        void    finishLuma();
        void    showRestoreFailed();
        void    retryRestore();
        void    askRestart();
        void    restart();
        void    back();

        void    addText(Article &article, float width, const std::string &text, Color color, float scale = kNormal);
        void    scrollArticle(Article &article, int visible, int amount);
        void    showMessage(const std::string &title, Color titleColor, const std::vector<std::pair<std::string, Color>> &body,
                            const std::string &accept = "", std::function<void()> onAccept = nullptr,
                            core::DialogButton focus = core::DialogButton::Accept, const std::string &cancel = "");

        bool    isOnConsole(const core::Game &game) const;
        bool    isListed(const core::Game &game) const;
        std::string pluginName(const std::string &id, const std::string &saved) const;
        std::string gameName(const std::string &titleId, const std::string &saved) const;
        const core::Game            *selectedHomeGame() const;
        const core::InstalledEntry  *selectedInstalled() const;
        const core::FoundPlugin     *selectedFile() const;
        const core::Version         &shownVersion() const;
        size_t  tabCount() const;

        void    draw();
        void    drawTopHeader(const std::string &title, const std::string &count, bool showStatus = true);
        void    layoutStatus();
        void    drawStatus();
        void    drawFooter(float width, const std::string &text);
        void    drawArticle(const Article &article, float top, int visible);
        void    drawScrollbar(const ListView &list);
        void    drawIcon(float x, float y, float size, const core::Game &game);
        float   drawRowBase(float y, float height, bool selected, const std::string &right, Color rightColor);
        void    drawRow(float y, float height, bool selected, const std::string &name, const std::string &right, const core::Game *game = nullptr,
                        Color nameColor = Color::Ink, Color rightColor = Color::Dim);
        void    drawPluginRow(float y, float height, bool selected, const core::Plugin &plugin, const std::string &right, int rank = 0);
        void    drawPluginName(float x, float y, float height, float room, const core::Plugin &plugin, bool hasBadge, Color color);
        void    drawSubTabs(float y, float height, const std::vector<core::Str> &names, size_t current, float scale);
        void    drawGameRows(const std::vector<size_t> &games);
        void    drawButton(float y, const std::string &text, bool primary, float x = 10, float width = kBottomWidth - 20);
        void    drawGameSummary(const core::Game &game, float bottom);
        void    drawEntrySummary(const core::InstalledEntry &entry, bool isMissing);
        void    drawFileSummary(const std::string &path, uint32_t size);
        void    drawTabs();
        void    drawPluginSummary(const core::Plugin &plugin, const core::Version &version);
        void    drawEmpty(float top, const std::vector<std::string> &lines);
        void    drawHomeTop();
        void    drawHomeBottom();
        void    drawPluginsTop();
        void    drawPluginsBottom();
        void    drawSearchTop();
        void    drawSearchBottom();
        void    drawDetailTop();
        void    drawDetailBottom();
        void    drawVersionsTop();
        void    drawVersionsBottom();
        void    drawMoreTop();
        void    drawMoreBottom();
        void    drawQrTop();
        void    drawQrBottom();
        void    drawChooseTop();
        void    drawChooseBottom();
        void    drawCheatListTop();
        void    drawCheatListBottom();
        void    drawCurrentCheats();
        void    drawCheatTop();
        void    drawCheatBottom();
        void    drawCodesTop();
        void    drawCodesBottom();
        void    drawCodeTextBottom();
        void    drawPlaceTop();
        void    drawPlaceBottom();
        void    drawManageBottom();
        void    drawCheatGamesTop();
        void    drawCheatGamesBottom();
        void    drawCheatRowTop();
        void    drawManageTop();
        void    drawCheatActionsBottom();
        void    drawNames(const ListView &list, const std::vector<std::string> &names, const std::vector<std::string> &rights = {});
        void    drawRecentTop();
        void    drawUpdatesTop();
        void    drawSettingsTop();
        void    drawSettingsBottom();
        void    drawLanguagesTop();
        void    drawThemesTop();
        void    drawSwitchTop();
        void    drawActionsTop();
        void    drawActionsBottom();
        void    drawChoices(const ListView &list, const std::vector<std::string> &names, size_t current);
        void    drawDialog(gfxScreen_t screen);
        void    drawBusy(gfxScreen_t screen);
        void    drawBar(float y, const core::ProgressView &view);

        Canvas                  _canvas;
        Input                   _input;
        platform::SdFileSystem  _sd;
        core::Installer         _installer;
        core::CheatStore        _cheats;
        core::StartupStatus     _startup = core::StartupStatus::Ok;
        platform::TitleScan     _titles;
        platform::SystemStatus  _status;
        float                   _clockX = kTopWidth, _percentX = kTopWidth, _batteryX = kTopWidth;

        core::Catalog           _catalog;
        bool                    _offline = false;
        std::vector<Screen>     _screens;
        Tab                     _tab = Tab::Local;

        ListView                _homeList;
        std::vector<size_t>     _homeGames;
        std::vector<core::RecentItem>   _recent;
        bool                    _hasPopular = false;
        Order                   _order = Order::Newest;
        std::vector<std::string>        _favorites;
        bool                    _favoritesReady = false;
        size_t                  _updateCount = 0;
        std::vector<core::BatchItem>    _updates;
        ListView                _pluginList;
        size_t                  _game = 0;
        bool                    _showsCheats = false;
        size_t                  _cheat = 0;
        CurrentCheats           _currentCheats;
        std::vector<core::CheatBackup>  _cheatBackups;
        std::string             _cheatText, _cheatTextId;
        core::CheatStatus       _cheatStatus = core::CheatStatus::Ok;
        bool                    _cheatFits = true;
        core::CheatSummary      _codes;
        std::vector<core::CheatRow> _codeRows;
        std::vector<std::string>    _codeLines;
        size_t                  _codeFolder = 0;
        int                     _codeReturn = 0;
        std::string             _codesTitle, _codeQuery;
        int                     _shownCode = -1;
        std::vector<PlaceWay>   _placeWays;
        std::string             _cheatTitle, _placeStamp, _keptName;
        std::vector<CheatGameRow>   _cheatGames;
        std::vector<CheatAction>    _cheatActions;
        ListView                _cheatList, _codeList, _lineList, _placeList, _manageList, _cheatGameList, _cheatActionList;
        ListView                _searchList;
        std::string             _query;
        bool                    _searchPlugins = false;
        std::vector<size_t>     _found;
        ListView                _targetList;
        size_t                  _plugin = 0;
        size_t                  _version = 0;
        ListView                _versionList;
        std::vector<size_t>     _targets;
        bool                    _noTarget = false;
        Article                 _article;
        core::Settings          _settings;
        FileTarget              _target;
        std::vector<Action>     _actions;
        ListView                _actionList;
        std::vector<MoreRow>    _more;
        ListView                _moreList;
        std::vector<SettingRow> _settingRows;
        core::QrCode            _qr;
        std::string             _qrTitle;
        std::vector<std::string> _qrLines;
        std::string             _notes;
        core::ScanResult        _scan;
        std::vector<core::KnownHash>    _hashes;
        std::vector<core::KnownFile>    _known, _newKnown;
        bool                    _scanned = false;
        bool                    _scanTried = false;
        ListView                _settingList, _languageList, _themeList, _switchList;
        core::Str               _switchTitle = core::Str::AppStartLabel;
        bool core::Settings::*  _switchValue = &core::Settings::updatesApp;

        Dialog                  _dialog;
        Busy                    _busy;
        bool                    _quit = false;
        bool                    _ignoreTouch = false;

        platform::Transfer      _transfer { _sd.progress() };
        core::ProgressView      _progress;
        core::RateMeter         _rate;
        core::Catalog           _newCatalog;
        bool                    _newOk = false;
        bool                    _newOffline = false;
        std::string             _newMessage;
        core::InstallPlan       _plan;
        core::Precheck          _precheck;
        bool                    _enoughSpace = false;
        platform::NetResult     _netResult;
        std::string             _netFile;
        core::InstallResult     _installResult;
        core::RemoveResult      _removeResult;
        core::ScanResult        _newScan;
        std::atomic<uint32_t>   _scanFolders { 0 }, _scanFound { 0 };
        core::FileCheck         _fileCheck;
        struct RiskFile
        {
            std::string path;
            uint8_t     risks = 0;
        };
        std::vector<RiskFile>   _risky;
        struct TroubledFile
        {
            std::string                 path;
            std::vector<core::Trouble>  troubles;
        };
        std::vector<TroubledFile>       _troubled;
        std::vector<std::string>        _crowded;
        std::vector<core::FoundPlugin>  _choices;
        std::string             _choiceTitle;
        ListView                _choiceList;
        uint32_t                _checkedCount = 0, _unreadCount = 0;
        bool                    _checkCancelled = false, _checkIncomplete = false;
        core::FileResult        _fileResult;
        core::DeleteResult      _deleteResult;

        core::AppPaths          _appPaths;
        core::AppSwapResult     _appSwap;
        core::AppRelease        _app, _newApp;
        bool                    _appKnown = false;
        std::string             _appError;
        bool                    _appChecked = false;
        bool                    _appReady = false;
        bool                    _appUpdated = false;
        bool                    _needsCatalog = true;
        bool                    _needsReplies = true;
        std::string             _token;
        core::RequestReplies    _replies;

        std::vector<core::BatchItem>    _batch;
        std::vector<core::BatchResult>  _batchResults;
        std::atomic<uint32_t>   _batchIndex { 0 };

        core::RunningLuma       _running;
        bool                    _lumaDetected = false;
        core::FirmPaths         _firmPaths;
        core::FirmInfo          _firm;
        std::string             _firmBackup;
        bool                    _firmSpace = false;
        bool                    _firmReady = false;
        bool                    _needsRestart = false;
        core::SwapResult        _swap;

        platform::Worker        _worker;
    };

    core::PadState  padState(const Input &input);
    bool        operateList(ListView &list, const Input &input);
    std::string sizeText(uint32_t bytes);
    std::string dateText(const std::string &date);
    std::string versionText(const core::Version &version);
    std::string downloadsText(const core::Plugin &plugin);
    std::string popularityText(const core::Plugin &plugin);
    std::string shownPath(const std::string &path);
    std::string placeText(const std::string &titleId);
}
