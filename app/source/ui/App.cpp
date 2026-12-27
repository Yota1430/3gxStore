#include "ui/App.hpp"
#include "core/SafePath.hpp"

#include <algorithm>
#include <cstdio>

namespace ui
{
    using namespace core;

#ifdef STORE_TEST
    static const char *const kCacheName = "/catalog-test.json";
#else
    static const char *const kCacheName = "/catalog.json";
#endif

    static constexpr uint64_t kQuietTime = 150;

    static uint64_t tickMs() { return static_cast<uint64_t>(static_cast<double>(svcGetSystemTick()) / CPU_TICKS_PER_MSEC); }

    static const char *const kSettingsName = "/settings.json";
    static const char *const kFavoritesName = "/favorites.json";

    std::string sizeText(uint32_t bytes)
    {
        char buffer[24];

        if (bytes < 100 * 1024)
            std::snprintf(buffer, sizeof(buffer), "%lu KB", static_cast<unsigned long>((bytes + 1023) / 1024));
        else
            std::snprintf(buffer, sizeof(buffer), "%.1f MB", static_cast<double>(bytes) / (1024 * 1024));
        return buffer;
    }

    std::string dateText(const std::string &date)
    {
        std::string text = date;

        if (language() == Language::Japanese)
            std::replace(text.begin(), text.end(), '-', '/');
        return text;
    }

    std::string versionText(const Version &version)
    {
        return version.prerelease ? fill(Str::PreRelease, version.name) : version.name;
    }

    std::string downloadsText(const Plugin &plugin)
    {
        return plugin.downloads < kShownDownloads ? std::string() : fill(Str::DownloadsShort, shortCount(plugin.downloads));
    }

    std::string popularityText(const Plugin &plugin)
    {
        const std::string downloads = plugin.downloads < kShownDownloads ? std::string() : fill(Str::Downloads, shortCount(plugin.downloads));
        const std::string stars = plugin.stars == 0 ? std::string() : fill(Str::Stars, std::to_string(plugin.stars));

        return downloads + (downloads.empty() || stars.empty() ? "" : "  ") + stars;
    }

    std::string placeText(const std::string &titleId)
    {
        return "/luma/plugins/" + (titleId == kAnyTitleId ? std::string(kDefaultPlugin) : titleId + "/");
    }

    std::string shownPath(const std::string &path) { return path.compare(0, 5, "sdmc:") == 0 ? path.substr(5) : path; }

    static std::string folderOf(const std::string &path) { return path.substr(0, path.rfind('/')); }

    PadState padState(const Input &input)
    {
        const auto has = [&](u32 key) { return (input.repeat & key) != 0; };

        return { has(KEY_DUP), has(KEY_DDOWN), has(KEY_DLEFT), has(KEY_DRIGHT), has(KEY_CPAD_UP), has(KEY_CPAD_DOWN), has(KEY_CPAD_LEFT), has(KEY_CPAD_RIGHT) };
    }

    static std::string joinLines(const std::vector<std::string> &items, size_t limit = 6)
    {
        std::string out;

        for (size_t i = 0; i < items.size() && i < limit; i++)
            out += (i == 0 ? "" : "\n") + items[i];
        if (items.size() > limit)
            out += "\n" + fill(Str::MoreItems, std::to_string(items.size() - limit));
        return out;
    }

    App::App(): _installer(_sd, Layout()), _cheats(_sd, CheatPaths()) {}

    bool App::init(const std::string &path)
    {
        if (!_canvas.init())
            return false;

        _startup = _installer.start();
        _settings = loadSettings(_sd, _installer.layout().home + kSettingsName, platform::systemLanguage());
        _favoritesReady = loadFavorites(_sd, _installer.layout().home + kFavoritesName, _favorites);
        setLanguage(_settings.language);
        _canvas.setTheme(kThemes[_settings.theme]);
        _status.init();
        _token = platform::consoleToken();
        _appPaths.target = path;
        _appPaths.temp = _installer.layout().temp() + "/app.part";
        _appPaths.record = _installer.layout().home + "/update.json";
        _firmPaths.temp = _installer.layout().temp() + "/luma.part";
        platform::networkInit();
        _screens = { Screen::Home };
        rescanTitles();
        selectTab(_titles.ok ? Tab::Local : Tab::All);
        if (_settings.updatesApp)
            checkApp(false);
        return true;
    }

    void App::exit()
    {
        _transfer.cancel = true;
        _worker.wait();
        platform::networkExit();
        _status.exit();
        _canvas.exit();
    }

    void App::run()
    {
        while (aptMainLoop() && !_quit)
        {
            readInput();
            update();
            if (_status.poll())
                layoutStatus();
            if (_busy.active && !_busy.isVisible)
            {
                gspWaitForVBlank();
                continue;
            }
            _canvas.begin();
            draw();
            _canvas.end();
        }
    }

    void App::readInput()
    {
        core::TouchMotion   &motion = _input.touch;
        const bool          wasTouching = motion.touching;
        const float         lastY = motion.y;
        touchPosition       touch;

        hidScanInput();
        _input.down = hidKeysDown();
        _input.repeat = hidKeysDownRepeat();
        motion.touching = (hidKeysHeld() & KEY_TOUCH) != 0;
        if (_ignoreTouch)
        {
            _ignoreTouch = motion.touching;
            motion.touching = false;
        }
        _input.tapped = false;
        motion.dragY = 0;
        motion.began = motion.touching && !wasTouching;
        if (motion.touching)
        {
            hidTouchRead(&touch);
            motion.x = touch.px;
            motion.y = touch.py;
            if (motion.began)
            {
                motion.startX = motion.x;
                motion.startY = motion.y;
                motion.dragging = false;
            }
            else
            {
                if (motion.y > motion.startY + 8 || motion.y < motion.startY - 8)
                    motion.dragging = true;
                if (motion.dragging)
                    motion.dragY = motion.y - lastY;
            }
        }
        else if (wasTouching)
            _input.tapped = !motion.dragging;
    }

    void App::addText(Article &article, float width, const std::string &text, Color color, float scale)
    {
        for (std::string &line : wrapText(text, width, _canvas.measure(scale)))
            article.lines.push_back({ std::move(line), color, scale });
    }

    void App::scrollArticle(Article &article, int visible, int amount)
    {
        const int last = std::max(0, static_cast<int>(article.lines.size()) - visible);

        article.first = std::min(std::max(article.first + amount, 0), last);
    }

    void App::showMessage(const std::string &title, Color titleColor, const std::vector<std::pair<std::string, Color>> &body,
                          const std::string &accept, std::function<void()> onAccept, DialogButton focus, const std::string &cancel)
    {
        _dialog = Dialog();
        _dialog.open = true;
        _dialog.title = title;
        _dialog.titleColor = titleColor;
        for (const auto &part : body)
            if (!part.first.empty())
                addText(_dialog.body, kTopWidth - 20, part.first, part.second);
        _dialog.accept = accept;
        _dialog.cancel = cancel.empty() ? tr(Str::Cancel) : cancel;
        _dialog.onAccept = std::move(onAccept);
        _dialog.focus = focus;
    }

    void App::startJob(Busy busy, std::function<void()> job)
    {
        _busy = std::move(busy);
        _busy.active = true;
        _busy.since = tickMs();
        _transfer.cancel = false;
        _sd.progress().begin(_busy.label, Unit::None);
        aptSetSleepAllowed(false);
        if (_busy.isLocked)
            aptSetHomeAllowed(false);
        if (!_worker.start(std::move(job)))
        {
            _busy = Busy();
            aptSetSleepAllowed(true);
            aptSetHomeAllowed(true);
            showMessage(tr(Str::CouldNotStart), Color::Warn, { { tr(Str::NoMemory), Color::Ink } });
        }
    }

    void App::back()
    {
        if (_screens.size() > 1)
            _screens.pop_back();
    }

    bool App::readSavedCatalog()
    {
        const std::string   cache = _installer.layout().home + kCacheName;
        std::string         text;

        for (const std::string &path : { cache, cache + ".new" })
            if (_sd.readText(path, text, kMaxCatalogSize)
                && parseCatalog(std::move(text), platform::kAllowLocalHttp, _newCatalog, &_sd.progress()) == CatalogError::None)
                return true;
        return false;
    }

    void App::loadCatalog(bool isManual)
    {
        Busy busy;

        busy.title = tr(Str::AppName);
        busy.label = Str::LoadingCatalog;
        busy.canCancel = true;
        busy.after = [this] { finishCatalog(); };
        startJob(std::move(busy), [this, usesSaved = !isManual && !_settings.updatesCatalog]
        {
            const std::string   cache = _installer.layout().home + kCacheName;
            const std::string   fresh = cache + ".new";
            const std::string   download = _installer.layout().temp() + "/catalog.part";
            std::string         text;

            _newOffline = false;
            prepareApp();
            if (!_lumaDetected)
            {
                _running = platform::detectLuma();
                _lumaDetected = true;
            }
            _newMessage.clear();
            if (usesSaved && readSavedCatalog())
            {
                _newOk = _newOffline = true;
                return;
            }
            _sd.progress().begin(Str::LoadingCatalog, Unit::Download);

            const platform::NetResult result = platform::HttpClient().getUnsized(CATALOG_URL, download, kMaxCatalogSize, _transfer);

            _newOk = result.status == platform::NetStatus::Ok;
            _newMessage = result.status == platform::NetStatus::Cancelled ? tr(Str::Canceled) : result.message;
            if (_newOk && !_sd.readText(download, text, kMaxCatalogSize))
            {
                _newOk = false;
                _newMessage = tr(Str::SdRead);
            }
            if (_newOk)
            {
                switch (parseCatalog(std::move(text), platform::kAllowLocalHttp, _newCatalog, &_sd.progress()))
                {
                    case CatalogError::None:
                        _sd.remove(fresh);
                        if (_sd.rename(download, fresh) && (_sd.type(cache) != EntryType::File || _sd.remove(cache)))
                            _sd.rename(fresh, cache);
                        return;
                    case CatalogError::BadSchema:
                        _newMessage = tr(Str::BadSchema);
                        break;
                    case CatalogError::BadJson:
                    case CatalogError::Empty:
                        _newMessage = tr(Str::BadCatalog);
                        break;
                }
                _newOk = false;
            }
            _sd.remove(download);
            if (readSavedCatalog())
                _newOk = _newOffline = true;
        });
    }

    void App::finishCatalog()
    {
        std::vector<std::pair<std::string, Color>> notes;

        if (_newOk)
        {
            _catalog = std::move(_newCatalog);
            _hashes.clear();
            _scanTried = _scanTried && _tab == Tab::SdCard;
            _offline = _newOffline;
            if (_offline && !_newMessage.empty())
                notes.push_back({ tr(Str::UsingSavedCatalog) + "\n" + _newMessage, Color::Ink });
        }
        else
            notes.push_back({ tr(_catalog.plugins.empty() ? Str::CouldNotLoadCatalog : Str::CouldNotReloadCatalog) + "\n" + _newMessage, Color::Warn });
        _newCatalog = Catalog();
        _hasPopular = !popularPlugins(_catalog, 1).empty();
        if (_order == Order::Popular && !_hasPopular)
            _order = Order::Newest;
        listRecent();
        selectTab(_tab);

        if (!_titles.ok)
            notes.push_back({ tr(Str::ShowingAllGames), Color::Warn });
        switch (_startup)
        {
            case StartupStatus::Ok:
                break;
            case StartupStatus::RolledBack:
                notes.push_back({ tr(Str::RolledBack), Color::Ink });
                break;
            case StartupStatus::RecordBroken:
                notes.push_back({ tr(Str::RecordReset), Color::Warn });
                break;
            case StartupStatus::Failed:
                notes.push_back({ tr(Str::RecordUnreadable) + "\n" + _installer.layout().home, Color::Warn });
                break;
        }
        if (!_canvas.hasJapaneseFont())
            notes.push_back({ tr(Str::NoJapaneseFont), Color::Warn });
        _startup = StartupStatus::Ok;
        _needsReplies = _needsReplies && _newMessage.empty();
        if (!notes.empty())
            showMessage(tr(Str::Notice), Color::Ink, notes);
    }

    void App::rescanTitles()
    {
        _titles = platform::scanTitles();
        _canvas.forgetMissingIcons();
    }

    bool App::isOnConsole(const Game &game) const
    {
        return game.isAny() || _titles.ids.count(game.id) != 0;
    }

    bool App::isListed(const Game &game) const
    {
        return (!game.plugins.empty() || !game.cheats.empty()) && (_tab == Tab::All || isOnConsole(game));
    }

    void App::listRecent()
    {
        switch (_order)
        {
            case Order::Newest:     _recent = recentPlugins(_catalog); break;
            case Order::Popular:    _recent = popularPlugins(_catalog); break;
            case Order::Favorites:  _recent = favoritePlugins(_catalog, _favorites); break;
        }
    }

    std::vector<App::Order> App::orders() const
    {
        return _hasPopular ? std::vector<Order> { Order::Newest, Order::Popular, Order::Favorites } : std::vector<Order> { Order::Newest, Order::Favorites };
    }

    size_t App::currentOrder() const
    {
        const std::vector<Order> all = orders();

        return static_cast<size_t>(std::find(all.begin(), all.end(), _order) - all.begin());
    }

    std::string App::starredName(const Plugin &plugin) const { return (isFavorite(_favorites, plugin.id) ? "\u2605 " : "") + plugin.name.shown(); }

    void App::toggleFavorite()
    {
        const std::string           &id = _catalog.plugins[_plugin].id;
        std::vector<std::string>    next = _favorites;

        if (isFavorite(next, id))
            next.erase(std::find(next.begin(), next.end(), id));
        else if (next.size() < kMaxFavorites)
            next.insert(next.begin(), id);
        else
        {
            showMessage(tr(Str::OrderFavorites), Color::Warn, { { tr(Str::FavoritesFull), Color::Ink } });
            return;
        }
        if (!_favoritesReady || !saveFavorites(_sd, _installer.layout().home + kFavoritesName, next))
        {
            showMessage(tr(Str::OrderFavorites), Color::Warn, { { tr(_favoritesReady ? Str::SdWrite : Str::SdRead), Color::Ink } });
            return;
        }
        _favorites = std::move(next);
        if (_tab == Tab::Recent && _order == Order::Favorites)
        {
            listRecent();
            selectTab(_tab);
        }
    }

    void App::setOrder(Order order)
    {
        if (order == _order)
            return;
        _order = order;
        listRecent();
        _homeList.reset(static_cast<int>(tabCount()));
    }

    void App::selectTab(Tab tab)
    {
        const bool  same = tab == _tab;
        const int   selected = _homeList.selected - static_cast<int>(headRows());

        _tab = tab;
        _updates = listUpdates(_catalog, _installer.db());
        _updateCount = _updates.size();
        if (tab != Tab::Installed)
            _updates = tab == Tab::SdCard ? listFileUpdates(_catalog, _installer, _scan.files, _known) : std::vector<BatchItem>();
        _homeGames.clear();
        if (tab == Tab::Local || tab == Tab::All)
            for (size_t i = 0; i < _catalog.games.size(); i++)
                if (isListed(_catalog.games[i]))
                    _homeGames.push_back(i);
        std::stable_partition(_homeGames.begin(), _homeGames.end(), [this](size_t i) { return !_catalog.games[i].isAny(); });

        const float top = kTabHeight + (canSort() ? kOrderHeight : 0);

        _homeList.place(top, kHeight - 26 - top, tab == Tab::Local || tab == Tab::All ? 39 : 31);
        _homeList.reset(static_cast<int>(tabCount()));
        if (same && _homeList.count > 0)
        {
            _homeList.selected = std::min(std::max(selected + static_cast<int>(headRows()), 0), _homeList.count - 1);
            _homeList.showSelected();
        }
        if (tab == Tab::SdCard && !_scanTried)
            startScan();
    }

    size_t App::tabCount() const
    {
        switch (_tab)
        {
            case Tab::Recent:       return _recent.size();
            case Tab::Installed:    return _installer.db().entries.size() + updateRows();
            case Tab::SdCard:       return _scan.files.size() + headRows();
            default:                return _homeGames.size();
        }
    }

    std::string App::pluginName(const std::string &id, const std::string &saved) const
    {
        const Plugin *plugin = _catalog.findPlugin(id);

        return plugin != nullptr ? plugin->name.shown() : saved;
    }

    std::string App::gameName(const std::string &titleId, const std::string &saved) const
    {
        const Game *game = _catalog.findGame(titleId);

        return game != nullptr ? game->name.shown() : saved;
    }

    const Game *App::selectedHomeGame() const
    {
        if (_homeGames.empty())
            return nullptr;
        return &_catalog.games[_homeGames[static_cast<size_t>(_homeList.selected)]];
    }

    const InstalledEntry *App::selectedInstalled() const
    {
        const size_t index = static_cast<size_t>(_homeList.selected);

        if (_tab != Tab::Installed || _homeList.count == 0 || index < updateRows())
            return nullptr;
        return &_installer.db().entries[index - updateRows()];
    }

    const FoundPlugin *App::selectedFile() const
    {
        const size_t index = static_cast<size_t>(_homeList.selected);

        if (_tab != Tab::SdCard || _homeList.count == 0 || index < headRows())
            return nullptr;
        return &_scan.files[index - headRows()];
    }

    bool operateList(ListView &list, const Input &input)
    {
        const Navigation way = navigate(padState(input), false);

        if (way.move != 0)
            list.move(way.move);
        if (way.page != 0)
            list.move(way.page * 5);

        const int touched = list.touch(input);

        if (touched >= 0)
        {
            if (touched == list.selected)
                return true;
            list.selected = touched;
            list.showSelected();
        }
        return input.pressed(KEY_A) && list.count > 0;
    }

    void App::updateHome()
    {
        if (_input.pressed(KEY_START))
        {
            _quit = true;
            return;
        }
        if (_input.pressed(KEY_SELECT))
        {
            openSettings();
            return;
        }

        const bool tapped = _input.tappedIn(0, 0, kBottomWidth, kTabHeight);

        if (_input.pressed(KEY_L | KEY_R) || tapped)
        {
            const Tab tab = static_cast<Tab>(tapped ? std::min(static_cast<int>(_input.touch.x * kTabCount / kBottomWidth), kTabCount - 1)
                                                    : stepTab(static_cast<int>(_tab), kTabCount, _input.pressed(KEY_R)));

            if (tab == _tab)
                return;
            if (tab == Tab::Local)
                rescanTitles();
            selectTab(tab);
            return;
        }

        if (_tab == Tab::Installed)
        {
            const InstalledEntry *entry = selectedInstalled();

            if (_input.pressed(KEY_B))
                selectTab(_titles.ok ? Tab::Local : Tab::All);
            else if (_input.pressed(KEY_X) && entry != nullptr)
                askRemove(*entry);
            else if (operateList(_homeList, _input))
            {
                entry = selectedInstalled();
                if (entry == nullptr)
                {
                    if (!_updates.empty())
                        askUpdate(_updates, tr(Str::UpdateAll));
                    return;
                }

                FileTarget          target;
                const InstalledFile *file = entry->plugin();

                target.isEntry = true;
                target.id = entry->id;
                target.titleId = entry->titleId;
                if (file != nullptr)
                {
                    target.path = _installer.layout().target(file->path);
                    target.isFound = _sd.size(target.path, target.size);
                }
                openActions(target);
            }
            return;
        }
        if (_tab == Tab::SdCard)
        {
            const FoundPlugin *file = nullptr;

            if (_input.pressed(KEY_B))
                selectTab(_titles.ok ? Tab::Local : Tab::All);
            else if (_input.pressed(KEY_X))
                startScan();
            else if (operateList(_homeList, _input))
            {
                if ((file = selectedFile()) == nullptr)
                {
                    if (isCheatRow(static_cast<size_t>(_homeList.selected)))
                        openCheatGames();
                    else if (!_updates.empty())
                        askUpdate(_updates, tr(Str::UpdateAll));
                    return;
                }

                FileTarget              target;
                const InstalledEntry    *owner = _installer.ownerOf(file->path);

                target.isFound = true;
                target.path = file->path;
                target.size = file->size;
                if (owner != nullptr)
                {
                    target.id = owner->id;
                    target.titleId = owner->titleId;
                }
                openActions(target);
            }
            return;
        }

        if (_input.pressed(KEY_Y) && !_catalog.plugins.empty())
        {
            _screens.push_back(Screen::Search);
            _searchPlugins = false;
            _query.clear();
            refreshSearch();
            askSearchText();
            if (_query.empty())
                back();
        }
        else if (canSort() && _input.pressed(KEY_X))
            setOrder(orders()[(currentOrder() + 1) % orders().size()]);
        else if (canSort() && _input.tappedIn(0, kTabHeight, kBottomWidth, kOrderHeight))
            setOrder(orders()[std::min(static_cast<size_t>(_input.touch.x * static_cast<float>(orders().size()) / kBottomWidth), orders().size() - 1)]);
        else if (_input.pressed(KEY_X) && (_offline || _catalog.plugins.empty()))
            loadCatalog(true);
        else if (_tab == Tab::Recent)
        {
            if (operateList(_homeList, _input) && !_recent.empty())
                openRecent(_recent[static_cast<size_t>(_homeList.selected)]);
        }
        else if (operateList(_homeList, _input) && !_homeGames.empty())
            openGame(_homeGames[static_cast<size_t>(_homeList.selected)]);
    }

    void App::openGame(size_t game)
    {
        _game = game;
        showCheatTab(_catalog.games[game].plugins.empty());
        _screens.push_back(Screen::Plugins);
    }

    void App::updatePlugins()
    {
        const Game &game = _catalog.games[_game];
        const bool  tapped = _input.tappedIn(0, 29, kBottomWidth, kOrderHeight) && (_input.touch.x >= kBottomWidth / 2) != _showsCheats;

        if (!game.cheats.empty() && !game.plugins.empty() && (_input.pressed(KEY_L | KEY_R) || tapped))
            showCheatTab(!_showsCheats);
        else if (_showsCheats)
            updateCheatList();
        else if (_input.pressed(KEY_B))
            back();
        else if (operateList(_pluginList, _input) && _pluginList.count > 0)
            openDetail(game.plugins[static_cast<size_t>(_pluginList.selected)], game.titleId);
        else if (_input.pressed(KEY_X) && canChoose() && !game.isAny())
            openChoose(game.titleId);
    }

    void App::askSearchText()
    {
        if (platform::inputText(tr(_searchPlugins ? Str::PluginName : Str::GameTitle), tr(Str::KeyboardSearch), 40, _query))
            _query = cleanText(_query, 40);
        hidScanInput();
        _ignoreTouch = true;
        refreshSearch();
    }

    void App::refreshSearch()
    {
        _found = _searchPlugins ? core::searchPlugins(_catalog, _query) : core::searchGames(_catalog, _query);
        _searchList.place(72, kHeight - 72 - 26, _searchPlugins ? 31 : 39);
        _searchList.reset(static_cast<int>(_found.size()));
    }

    void App::updateSearch()
    {
        const bool tapTab = _input.tappedIn(0, 0, kBottomWidth, 32) && (_input.touch.x >= kBottomWidth / 2) != _searchPlugins;

        if (_input.pressed(KEY_B))
            back();
        else if (_input.pressed(KEY_L | KEY_R) || tapTab)
        {
            _searchPlugins = !_searchPlugins;
            refreshSearch();
        }
        else if (_input.pressed(KEY_Y) || _input.tappedIn(0, 32, kBottomWidth, 40))
            askSearchText();
        else if (operateList(_searchList, _input) && !_found.empty())
        {
            const size_t index = _found[static_cast<size_t>(_searchList.selected)];

            if (_searchPlugins)
                openDetail(index, "");
            else
                openGame(index);
        }
    }

    const Version &App::shownVersion() const { return _catalog.plugins[_plugin].versions[_version]; }

    void App::openDetail(size_t index, const std::string &titleId)
    {
        const Plugin    &plugin = _catalog.plugins[index];
        const Game      *game = _catalog.findGame(titleId);

        _plugin = index;
        _screens.push_back(Screen::Detail);
        selectVersion(game != nullptr ? plugin.defaultVersion(static_cast<size_t>(game - _catalog.games.data())) : plugin.defaultVersion(), titleId);
    }

    void App::openRecent(const RecentItem &item)
    {
        _plugin = item.plugin;
        _screens.push_back(Screen::Detail);
        selectVersion(item.version, "");
    }

    void App::selectVersion(size_t index, const std::string &titleId)
    {
        const Plugin                    &plugin = _catalog.plugins[_plugin];
        const Version                   &version = plugin.versions[index];
        const std::vector<uint16_t>     &games = plugin.gamesOf(version);
        const float                     width = kTopWidth - 20;

        _version = index;
        _targets.clear();
        for (size_t game : games)
            if (isOnConsole(_catalog.games[game]))
                _targets.push_back(game);
        _noTarget = _targets.empty();
        if (_noTarget)
            _targets.assign(games.begin(), games.end());
        _targetList.place(27, kHeight - 27 - 78, 31);
        _targetList.selectionFollows = false;
        _targetList.reset(static_cast<int>(_targets.size()));
        for (size_t i = 0; i < _targets.size(); i++)
            if (_catalog.games[_targets[i]].titleId == titleId)
                _targetList.selected = static_cast<int>(i);
        _targetList.showSelected();

        const std::string numbers = popularityText(plugin);

        _article = Article();
        addText(_article, width, fill(Str::DetailVersion, versionText(version)) + "  " + dateText(plugin.dateOf(version)), Color::Ink);
        if (plugin.isCautious())
            addText(_article, width, tr(Str::CautionBadge) + ": " + plugin.caution.shown(), Color::Warn);
        if (!plugin.author.shown().empty())
            addText(_article, width, fill(Str::Author, plugin.author.shown()), Color::Ink);
        if (!plugin.source.empty())
        {
            const size_t scheme = plugin.source.find("://");

            addText(_article, width, fill(Str::Source, plugin.source.substr(scheme == std::string::npos ? 0 : scheme + 3)), Color::Ink);
        }
        if (!numbers.empty())
            addText(_article, width, numbers, Color::Ink);
        if (!plugin.permission.shown().empty())
            addText(_article, width, fill(Str::Redistribution, plugin.permission.shown()), Color::Dim);
        if (version.isOldFormat())
            addText(_article, width, tr(Str::OldFormat), Color::Warn);
        if (!plugin.description.shown().empty())
        {
            addText(_article, width, "", Color::Ink);
            addText(_article, width, plugin.description.shown(), Color::Ink);
        }
    }

    void App::updateDetail()
    {
        const Navigation way = navigate(padState(_input), _article.lines.size() > static_cast<size_t>(kDetailLines));

        scrollArticle(_article, kDetailLines, way.scroll);
        if (_input.pressed(KEY_B))
        {
            back();
            return;
        }

        if (_input.pressed(KEY_X))
        {
            openVersions();
            return;
        }

        if (_input.pressed(KEY_Y) || _input.tappedIn(kMoreX, kHeight - 70, kBottomWidth - kMoreX - 10, 36))
        {
            openMore();
            return;
        }

        const int touched = _targetList.touch(_input);

        if (way.move != 0)
            _targetList.move(way.move);
        if (touched >= 0)
            _targetList.selected = touched;
        else if (_input.pressed(KEY_A) || _input.tappedIn(10, kHeight - 70, kMoreX - 18, 36))
            beginInstall();
    }

    void App::openVersions()
    {
        _versionList.place(0, kHeight - 26, 31);
        _versionList.reset(static_cast<int>(_catalog.plugins[_plugin].versions.size()));
        _versionList.selected = static_cast<int>(_version);
        _versionList.showSelected();
        _screens.push_back(Screen::Versions);
    }

    void App::updateVersions()
    {
        if (_input.pressed(KEY_B))
            back();
        else if (operateList(_versionList, _input))
        {
            const std::string titleId = _catalog.games[_targets[static_cast<size_t>(_targetList.selected)]].titleId;

            back();
            selectVersion(static_cast<size_t>(_versionList.selected), titleId);
        }
    }

    void App::openSettings()
    {
        _settingRows = { SettingRow::Language, SettingRow::Theme, SettingRow::AppStart, SettingRow::CatalogUpdate, SettingRow::AppUpdate, SettingRow::Luma, SettingRow::SdCheck, SettingRow::Diagnose, SettingRow::Request, SettingRow::Replies, SettingRow::Credits };
        if (requestPage().empty())
            _settingRows.erase(std::find(_settingRows.begin(), _settingRows.end(), SettingRow::Request));
        if (requestPage().empty() || _token.empty())
            _settingRows.erase(std::find(_settingRows.begin(), _settingRows.end(), SettingRow::Replies));
        _settingList.place(0, kHeight - 26, 26);
        _settingList.reset(static_cast<int>(_settingRows.size()));
        _screens.push_back(Screen::Settings);
    }

    void App::updateSettings()
    {
        if (_input.pressed(KEY_B | KEY_SELECT))
            back();
        else if (operateList(_settingList, _input))
        {
            switch (_settingRows[static_cast<size_t>(_settingList.selected)])
            {
                case SettingRow::Language:      openLanguages(); break;
                case SettingRow::Theme:         openThemes(); break;
                case SettingRow::AppStart:      openSwitch(Str::AppStartLabel, &Settings::updatesApp); break;
                case SettingRow::CatalogUpdate: openSwitch(Str::CatalogUpdateLabel, &Settings::updatesCatalog); break;
                case SettingRow::AppUpdate:     _appUpdated || hasAppUpdate() ? openAppUpdate() : checkApp(true); break;
                case SettingRow::Luma:          openLuma(); break;
                case SettingRow::SdCheck:       startSdCheck(); break;
                case SettingRow::Diagnose:      startDiagnosis(""); break;
                case SettingRow::Request:       openRequest(); break;
                case SettingRow::Replies:       loadReplies(true); break;
                case SettingRow::Credits:       break;
            }
        }
    }

    void App::saveSettings()
    {
        if (!core::saveSettings(_sd, _installer.layout().home + kSettingsName, _settings))
            showMessage(tr(Str::CouldNotSave), Color::Warn, { { tr(Str::SdWrite), Color::Ink } });
    }

    void App::openLanguages()
    {
        _languageList.place(0, kHeight - 26, 31);
        _languageList.reset(static_cast<int>(kLanguageCount));
        _languageList.selected = static_cast<int>(_settings.language);
        _screens.push_back(Screen::Languages);
    }

    void App::updateLanguages()
    {
        if (_input.pressed(KEY_B))
            back();
        else if (operateList(_languageList, _input))
        {
            _settings.language = static_cast<Language>(_languageList.selected);
            setLanguage(_settings.language);
            _status.refresh();
            back();
            saveSettings();
        }
    }

    void App::openSwitch(Str title, bool Settings::*value)
    {
        _switchTitle = title;
        _switchValue = value;
        _switchList.place(0, kHeight - 26, 31);
        _switchList.reset(2);
        _switchList.selected = _settings.*value ? 0 : 1;
        _screens.push_back(Screen::Switch);
    }

    void App::updateSwitch()
    {
        if (_input.pressed(KEY_B))
            back();
        else if (operateList(_switchList, _input))
        {
            _settings.*_switchValue = _switchList.selected == 0;
            back();
            saveSettings();
        }
    }

    void App::openThemes()
    {
        _themeList.place(0, kHeight - 26, 31);
        _themeList.reset(static_cast<int>(kThemes.size()));
        _themeList.selected = static_cast<int>(_settings.theme);
        _screens.push_back(Screen::Themes);
    }

    void App::updateThemes()
    {
        const bool accept = operateList(_themeList, _input);

        if (_input.pressed(KEY_B))
            back();
        else if (accept)
        {
            _settings.theme = static_cast<size_t>(_themeList.selected);
            back();
            saveSettings();
        }
        _canvas.setTheme(kThemes[_screens.back() == Screen::Themes ? static_cast<size_t>(_themeList.selected) : _settings.theme]);
    }

    void App::beginInstall()
    {
        if (_catalog.plugins[_plugin].isCautious())
            askCaution(1);
        else
            planInstall();
    }

    void App::askCaution(int step)
    {
        const Plugin &plugin = _catalog.plugins[_plugin];

        if (step == 1)
            showMessage(tr(Str::CautionBadge), Color::Warn, { { plugin.name.shown(), Color::Ink }, { plugin.caution.shown(), Color::Warn } },
                        tr(Str::CautionNext), [this] { askCaution(2); }, DialogButton::Cancel);
        else
            showMessage(tr(Str::CautionAgain), Color::Warn, { { tr(Str::CautionSure), Color::Warn } }, tr(Str::Install),
                        [this] { planInstall(); }, DialogButton::Cancel);
    }

    void App::planInstall()
    {
        const Plugin    &plugin = _catalog.plugins[_plugin];
        const Game      &game = _catalog.games[_targets[static_cast<size_t>(_targetList.selected)]];
        Busy            busy;

        if (!Installer::makePlan(_catalog, plugin, shownVersion(), game, platform::kAllowLocalHttp, _plan))
        {
            showMessage(tr(Str::CannotInstall), Color::Warn, { { tr(Str::BadPath), Color::Ink } });
            return;
        }

        busy.title = plugin.name.shown();
        busy.label = Str::CheckingSd;
        busy.after = [this]
        {
            std::vector<std::pair<std::string, Color>> notes;

            if (!_precheck.ok)
            {
                showMessage(tr(Str::CannotInstall), Color::Warn, { { tr(Str::SdRead) + "\n" + _precheck.path, Color::Ink } });
                return;
            }
            if (!_enoughSpace)
            {
                showMessage(tr(Str::CannotInstall), Color::Warn, { { fill(Str::NoSpace, sizeText(_plan.requiredSize)), Color::Ink } });
                return;
            }
            if (_precheck.replaces)
                notes.push_back({ _precheck.replacedName.empty() ? tr(Str::ReplacesFile)
                                    : fill(Str::ReplacesNamed, pluginName(_precheck.replacedId, _precheck.replacedName)), Color::Warn });
            if (!_precheck.others.empty())
                notes.push_back({ tr(Str::OtherPlugins) + "\n" + joinLines(_precheck.others), Color::Warn });
            if (!_precheck.movedPath.empty())
                notes.push_back({ tr(Str::MovedPlugin) + "\n" + _precheck.movedPath, Color::Warn });
            if (notes.empty())
                runInstall(false);
            else
                showMessage(pluginName(_plan.id, _plan.name), Color::Ink, notes, tr(_precheck.replaces ? Str::Replace : Str::Install),
                            [this, replace = _precheck.replaces] { runInstall(replace); });
        };
        startJob(std::move(busy), [this]
        {
            constexpr uint64_t  kMargin = 2 * 1024 * 1024;
            uint64_t            space = 0;

            _installer.cleanTemp();
            _precheck = _installer.precheck(_plan);
            _enoughSpace = platform::sdFreeSpace(space) && space >= _plan.requiredSize + kMargin;
        });
    }

    void App::runInstall(bool allowReplace)
    {
        Busy busy;

        busy.title = pluginName(_plan.id, _plan.name);
        busy.label = Str::Downloading;
        busy.note = tr(Str::DownloadNote);
        busy.canCancel = true;
        busy.after = [this] { finishInstall(); };
        startJob(std::move(busy), [this, allowReplace]
        {
            _netFile.clear();
            _netResult = downloadAll();
            if (_netResult.status == platform::NetStatus::Ok)
            {
                _installResult = _installer.install(_plan, allowReplace, [this] { return _transfer.cancel.load(); });
            }
            _installer.cleanTemp();
            syncScan(_installer.layout().folderOf(_plan.titleId));
            if (_plan.oldFormat && !_running.canLoadOld)
                checkLuma();
        });
    }

    static std::string archiveName(const PlanArchive &archive) { return archive.url.substr(archive.url.rfind('/') + 1); }

    platform::NetResult App::downloadAll()
    {
        using platform::NetResult;
        using platform::NetStatus;

        platform::HttpClient    client;
        const std::string       folder = _installer.layout().temp() + "/";

        _sd.progress().begin(Str::Downloading, Unit::Download, _plan.downloadSize);
        for (const PlanArchive &archive : _plan.archives)
        {
            const NetResult got = client.getFile(archive.url, folder + archive.temp, archive.size, _transfer);

            _netFile = archiveName(archive);
            if (got.status != NetStatus::Ok)
                return got;
        }
        for (const PlanFile &file : _plan.files)
        {
            if (file.archive >= 0)
                continue;

            const NetResult got = client.getFile(file.url, folder + file.temp, file.size, _transfer);

            _netFile = file.path;
            if (got.status != NetStatus::Ok)
                return got;
        }
        return unpackAll();
    }

    platform::NetResult App::unpackAll()
    {
        using platform::NetResult;
        using platform::NetStatus;

        uint32_t total = 0;

        if (_plan.archives.empty())
            return { NetStatus::Ok, "" };
        for (const PlanArchive &archive : _plan.archives)
            total += archive.size;
        for (const PlanFile &file : _plan.files)
            total += file.archive >= 0 ? file.size : 0;
        _sd.progress().begin(Str::Extracting, Unit::Bytes, total);
        for (size_t i = 0; i < _plan.archives.size(); i++)
        {
            _netFile = archiveName(_plan.archives[i]);

            const NetResult unpacked = _transfer.cancel ? NetResult { NetStatus::Cancelled, "" } : unpack(i);

            if (unpacked.status != NetStatus::Ok)
                return unpacked;
        }
        return { NetStatus::Ok, "" };
    }

    platform::NetResult App::unpack(size_t index)
    {
        using platform::NetStatus;

        const PlanArchive           &archive = _plan.archives[index];
        const std::string           folder = _installer.layout().temp() + "/";
        const std::string           path = folder + archive.temp;
        std::vector<ZipRequest>     requests;
        std::vector<std::string>    targets;
        std::string                 sha256;
        uint32_t                    size = 0;

        if (!_sd.hash(path, sha256, size))
            return { NetStatus::Failed, tr(Str::SdRead) };
        if (size != archive.size || sha256 != archive.sha256)
            return { NetStatus::Mismatch, "" };

        for (const PlanFile &file : _plan.files)
            if (file.archive == static_cast<int>(index))
            {
                requests.push_back({ file.member, file.size });
                targets.push_back(folder + file.temp);
            }

        ZipError error;
        {
            const std::unique_ptr<ByteSource> source = platform::openSource(path);

            if (!source)
                return { NetStatus::Failed, tr(Str::SdRead) };
            error = extractZip(*source, requests, [&](size_t i) { return platform::openSink(targets[i]); }, [this] { return _transfer.cancel.load(); },
                               &_sd.progress());
        }
        _sd.remove(path);
        switch (error)
        {
            case ZipError::None:        return { NetStatus::Ok, "" };
            case ZipError::Cancelled:   return { NetStatus::Cancelled, "" };
            case ZipError::WriteFailed: return { NetStatus::Failed, tr(Str::SdWrite) };
            default:                    return { NetStatus::Failed, fill(Str::BadZip, std::to_string(static_cast<int>(error))) };
        }
    }

    void App::finishInstall()
    {
        const std::string name = pluginName(_plan.id, _plan.name);

        if (_netResult.status == platform::NetStatus::Cancelled)
        {
            showMessage(tr(Str::CanceledShort), Color::Ink, { { tr(Str::NothingChanged), Color::Ink } });
            return;
        }
        if (_netResult.status == platform::NetStatus::Mismatch)
        {
            showMessage(tr(Str::CouldNotInstall), Color::Warn, { { tr(Str::Mismatch), Color::Ink }, { _netFile, Color::Dim } });
            return;
        }
        if (_netResult.status == platform::NetStatus::Failed)
        {
            showMessage(tr(Str::CouldNotInstall), Color::Warn, { { _netResult.message, Color::Ink }, { _netFile, Color::Dim } });
            return;
        }

        const std::string &path = _installResult.path;

        selectTab(_tab);
        if (_installResult.status == InstallStatus::Ok)
            _screens.erase(std::remove(_screens.begin(), _screens.end(), Screen::Actions), _screens.end());
        switch (_installResult.status)
        {
            case InstallStatus::Ok:
            {
                std::vector<std::pair<std::string, Color>> notes = {
                    { name + "  " + _plan.version, Color::Ink }, { gameName(_plan.titleId, _plan.gameName), Color::Ink }, { placeText(_plan.titleId), Color::Dim } };

                if (!_installResult.kept.empty())
                    notes.push_back({ tr(Str::KeptExisting) + "\n" + joinLines(_installResult.kept, 3), Color::Warn });
                if (!_plan.oldFormat || _running.canLoadOld)
                {
                    showMessage(tr(Str::Installed), Color::Ok, notes);
                    break;
                }
                switch (lumaPlan())
                {
                    case LumaPlan::Restart:
                        _needsRestart = true;
                        notes.push_back({ tr(Str::OldFormat) + "\n" + tr(Str::LumaRestartToUse), Color::Warn });
                        showMessage(tr(Str::Installed), Color::Ok, notes, tr(Str::Restart), [this] { restart(); }, DialogButton::Cancel, tr(Str::Later));
                        break;
                    case LumaPlan::Install:
                    case LumaPlan::Update:
                    case LumaPlan::NoSpace:
                    case LumaPlan::LowBattery:
                    case LumaPlan::UnknownBattery:
                        notes.push_back({ tr(_firm.isFork() ? Str::LumaAskUpdate : Str::LumaAsk), Color::Warn });
                        showMessage(tr(Str::Installed), Color::Ok, notes, tr(_firm.isFork() ? Str::LumaUpdate : Str::LumaSwitch), [this] { openLuma(); },
                                    DialogButton::Cancel, tr(Str::NotNow));
                        break;
                    default:
                        notes.push_back({ tr(Str::OldFormat), Color::Warn });
                        showMessage(tr(Str::Installed), Color::Ok, notes);
                        break;
                }
                break;
            }
            case InstallStatus::Cancelled:
                showMessage(tr(Str::CanceledShort), Color::Ink, { { tr(Str::NothingChanged), Color::Ink } });
                break;
            case InstallStatus::BadFile:
                showMessage(tr(Str::CouldNotInstall), Color::Warn, { { tr(Str::Mismatch), Color::Ink }, { path, Color::Dim } });
                break;
            case InstallStatus::NeedsConfirm:
                showMessage(tr(Str::CouldNotInstall), Color::Warn, { { tr(Str::SameName), Color::Ink }, { path, Color::Dim } });
                break;
            case InstallStatus::Failed:
                showMessage(tr(Str::CouldNotInstall), Color::Warn, { { tr(Str::InstallFailed), Color::Ink }, { path, Color::Dim } });
                break;
            case InstallStatus::RollbackFailed:
                showMessage(tr(Str::CouldNotInstall), Color::Warn, { { tr(Str::RollbackFailed), Color::Ink }, { path, Color::Dim } });
                break;
        }
    }

    void App::askRemove(const InstalledEntry &entry)
    {
        const InstalledFile *file = entry.plugin();
        const std::string   path = file == nullptr ? placeText(entry.titleId) : shownPath(_installer.layout().target(file->path));

        showMessage(tr(Str::RemoveQuestion), Color::Ink, { { pluginName(entry.id, entry.name), Color::Ink }, { gameName(entry.titleId, entry.gameName), Color::Ink }, { path, Color::Dim },
                    { tr(Str::RemoveNote), Color::Dim }, { tr(Str::CannotUndo), Color::Warn } }, tr(Str::Remove),
                    [this, id = entry.id, title = entry.titleId, name = pluginName(entry.id, entry.name)] { runRemove(id, title, name); }, DialogButton::Cancel);
    }

    void App::runRemove(const std::string &id, const std::string &titleId, const std::string &name)
    {
        Busy busy;

        busy.title = name;
        busy.label = Str::Removing;
        busy.after = [this, name] { showRemoval(name); };
        startJob(std::move(busy), [this, id, titleId]
        {
            _removeResult = _installer.remove(id, titleId);
            syncScan(_installer.layout().folderOf(titleId));
        });
    }

    void App::showRemoval(const std::string &name)
    {
        std::vector<std::pair<std::string, Color>> notes = { { name, Color::Ink } };

        if (!_removeResult.keptShared.empty())
            notes.push_back({ tr(Str::KeptShared) + "\n" + joinLines(_removeResult.keptShared, 3), Color::Dim });
        if (!_removeResult.keptChanged.empty())
            notes.push_back({ tr(Str::KeptChanged) + "\n" + joinLines(_removeResult.keptChanged, 3), Color::Warn });
        if (!_removeResult.failed.empty())
            notes.push_back({ tr(Str::FailedFiles) + "\n" + joinLines(_removeResult.failed, 3), Color::Warn });
        else if (!_removeResult.ok)
            notes.push_back({ tr(Str::RecordNotWritten), Color::Warn });
        closeActions();
        showMessage(tr(_removeResult.ok ? Str::Removed : Str::CouldNotRemove), _removeResult.ok ? Color::Ok : Color::Warn, notes);
    }

    void App::startScan()
    {
        Busy busy;

        _scanTried = true;
        _scanFolders = 0;
        _scanFound = 0;
        busy.title = tr(Str::TabSdCard);
        busy.label = Str::Scanning;
        busy.canCancel = true;
        busy.isScan = true;
        busy.after = [this]
        {
            if (!_newScan.cancelled)
            {
                _scan = std::move(_newScan);
                _known = std::move(_newKnown);
                _scanned = true;
            }
            _newScan = ScanResult();
            _newKnown.clear();
            selectTab(_tab);
        };
        startJob(std::move(busy), [this]
        {
            ScanOptions options;

            options.skipped = { _installer.layout().temp() };
            options.cancelled = [this] { return _transfer.cancel.load(); };
            options.progress = [this](size_t folders, size_t files)
            {
                _scanFolders = static_cast<uint32_t>(folders);
                _scanFound = static_cast<uint32_t>(files);
            };
            _newKnown.clear();
            _newScan = scanPlugins(_sd, options);
            if (!_newScan.cancelled)
                identifyFiles(_sd, _catalog, knownHashes(), _installer.layout().plugins, _newScan.files, options.cancelled, _newKnown);
        });
    }

    void App::startSdCheck()
    {
        Busy busy;

        _scanFolders = 0;
        _scanFound = 0;
        busy.title = tr(Str::SdCheck);
        busy.label = Str::SdChecking;
        busy.canCancel = true;
        busy.isScan = true;
        busy.after = [this] { showSdCheck(); };
        startJob(std::move(busy), [this]
        {
            ScanOptions options;

            options.skipped = { _installer.layout().temp() };
            options.cancelled = [this] { return _transfer.cancel.load(); };
            options.progress = [this](size_t folders, size_t files)
            {
                _scanFolders = static_cast<uint32_t>(folders);
                _scanFound = static_cast<uint32_t>(files);
            };

            const ScanResult found = scanPlugins(_sd, options);

            _risky.clear();
            _checkedCount = _unreadCount = 0;
            _checkCancelled = found.cancelled;
            _checkIncomplete = found.incomplete;
            _scanFound = 0;
            for (const FoundPlugin &file : found.files)
            {
                if (_checkCancelled || _transfer.cancel.load())
                {
                    _checkCancelled = true;
                    break;
                }

                const auto  source = _sd.open(file.path);
                uint8_t     risks = 0;

                if (source == nullptr || !scanRisks(*source, risks))
                    _unreadCount++;
                else
                {
                    _checkedCount++;
                    if (risks != 0)
                        _risky.push_back({ file.path, risks });
                }
                _scanFound++;
            }
            if (_risky.empty() || _checkCancelled)
                return;

            const std::vector<KnownHash> &listed = knownHashes();

            _risky.erase(std::remove_if(_risky.begin(), _risky.end(), [&](const RiskFile &file)
            {
                std::string sha256;
                uint32_t    size = 0;

                return _sd.hash(file.path, sha256, size) && core::isListed(listed, sha256);
            }), _risky.end());
        });
    }

    const std::vector<KnownHash> &App::knownHashes()
    {
        if (_hashes.empty())
            _hashes = listHashes(_catalog, platform::kAllowLocalHttp);
        return _hashes;
    }

    const KnownFile *App::knownFile(const std::string &path) const
    {
        const auto found = std::find_if(_known.begin(), _known.end(), [&](const KnownFile &file) { return file.path == path; });

        return found != _known.end() ? &*found : nullptr;
    }

    const BatchItem *App::fileUpdate(const std::string &path) const
    {
        const auto found = std::find_if(_updates.begin(), _updates.end(), [&](const BatchItem &item) { return !item.path.empty() && item.path == path; });

        return found != _updates.end() ? &*found : nullptr;
    }

    const BatchItem *App::targetUpdate() const
    {
        if (!_target.isEntry)
            return fileUpdate(_target.path);

        const auto found = std::find_if(_updates.begin(), _updates.end(), [&](const BatchItem &item) { return item.path.empty() && item.id == _target.id && item.titleId == _target.titleId; });

        return found != _updates.end() ? &*found : nullptr;
    }

    void App::showSdCheck()
    {
        static constexpr std::pair<uint8_t, Str> kReasons[] = { { kRiskPin, Str::RiskPin }, { kRiskLumaConfig | kRiskLumaIni, Str::RiskLumaConfig },
                                                                { kRiskBoot, Str::RiskBoot }, { kRiskNand, Str::RiskNand },
                                                                { kRiskWipe, Str::RiskWipe }, { kRiskHidden, Str::RiskHidden } };

        if (_checkCancelled)
            return;

        std::vector<std::pair<std::string, Color>> body = { { fill(Str::SdCheckCount, std::to_string(_checkedCount)), Color::Ink } };

        if (_unreadCount != 0)
            body.push_back({ fill(Str::SdCheckUnread, std::to_string(_unreadCount)), Color::Warn });
        if (_checkIncomplete)
            body.push_back({ tr(Str::ScanIncomplete), Color::Warn });
        for (const RiskFile &file : _risky)
        {
            body.push_back({ "\n" + shownPath(file.path), Color::Ink });
            for (const auto &reason : kReasons)
                if ((file.risks & reason.first) != 0)
                    body.push_back({ tr(reason.second), Color::Warn });
        }
        if (!_risky.empty())
            body.push_back({ "\n" + tr(Str::SdCheckAction), Color::Ink });
        body.push_back({ (_risky.empty() ? "\n" : "") + tr(Str::SdCheckLimit), Color::Dim });
        showMessage(tr(_risky.empty() ? Str::SdCheckNone : Str::SdCheckFound), _risky.empty() ? Color::Ok : Color::Warn, body);
    }

    void App::syncScan(const std::string &folder)
    {
        if (!_scanned)
            return;

        const std::string           key = foldCase(folder);
        const auto                  isInside = [&](const std::string &path) { return foldCase(folderOf(path)) == key; };
        std::vector<FoundPlugin>    files;

        refreshFolder(_sd, folder, _scan);
        _known.erase(std::remove_if(_known.begin(), _known.end(), [&](const KnownFile &file) { return isInside(file.path); }), _known.end());
        for (const FoundPlugin &file : _scan.files)
            if (isInside(file.path))
                files.push_back(file);
        identifyFiles(_sd, _catalog, knownHashes(), _installer.layout().plugins, files, nullptr, _known);
    }

    void App::selectFile(const std::string &path)
    {
        if (_tab != Tab::SdCard)
            return;
        for (size_t i = 0; i < _scan.files.size(); i++)
            if (foldCase(_scan.files[i].path) == foldCase(path))
                _homeList.selected = static_cast<int>(i + headRows());
        _homeList.showSelected();
    }

    void App::openActions(const FileTarget &target)
    {
        PluginFileName  file;
        std::string     titleId;

        _target = target;
        _actions.clear();
        if (targetUpdate() != nullptr)
            _actions.push_back(Action::Update);
        if (!target.id.empty() && _catalog.findPlugin(target.id) != nullptr)
            _actions.push_back(Action::Details);
        if (target.isFound && splitPluginPath(target.path, file))
        {
            _actions.push_back(Action::Rename);
            _actions.push_back(file.isDisabled() ? Action::Enable : Action::Disable);
            if (canChoose() && placeOf(file, _installer.layout().plugins, titleId) == PluginPlace::Game)
                _actions.push_back(Action::Choose);
            _actions.push_back(Action::Diagnose);
        }
        _actions.push_back(target.isEntry ? Action::Remove : Action::Delete);
        _actionList.place(0, kHeight - 26, 31);
        _actionList.reset(static_cast<int>(_actions.size()));
        _screens.push_back(Screen::Actions);
    }

    void App::closeActions()
    {
        if (_screens.back() == Screen::Actions)
            back();
        selectTab(_tab);
    }

    void App::updateActions()
    {
        if (_input.pressed(KEY_B))
        {
            back();
            return;
        }
        if (!operateList(_actionList, _input))
            return;

        PluginFileName  file;
        std::string     titleId;

        splitPluginPath(_target.path, file);
        switch (_actions[static_cast<size_t>(_actionList.selected)])
        {
            case Action::Update:
                if (const BatchItem *item = targetUpdate())
                    askUpdate({ *item }, batchName(*item));
                break;
            case Action::Details:
                if (const Plugin *plugin = _catalog.findPlugin(_target.id))
                    openDetail(static_cast<size_t>(plugin - _catalog.plugins.data()), _target.titleId);
                break;
            case Action::Rename:
                askRename();
                break;
            case Action::Enable:
                askEnable();
                break;
            case Action::Disable:
                file.suffix = ".bk";
                runMove(file.path());
                break;
            case Action::Choose:
                if (placeOf(file, _installer.layout().plugins, titleId) == PluginPlace::Game)
                    openChoose(titleId);
                break;
            case Action::Diagnose:
                startDiagnosis(_target.path);
                break;
            case Action::Delete:
                askDelete();
                break;
            case Action::Remove:
                if (const InstalledEntry *entry = _installer.find(_target.id, _target.titleId))
                    askRemove(*entry);
                break;
        }
    }

    void App::askRename()
    {
        PluginFileName  file;
        std::string     titleId;

        splitPluginPath(_target.path, file);
        if (placeOf(file, _installer.layout().plugins, titleId) == PluginPlace::AnyGame)
            showMessage(tr(Str::Rename), Color::Ink, { { file.name(), Color::Ink }, { tr(Str::RenameDefault), Color::Warn } }, tr(Str::Rename), [this] { enterNewName(); });
        else
            enterNewName();
    }

    void App::enterNewName()
    {
        PluginFileName file;

        splitPluginPath(_target.path, file);

        std::string text = file.base;
        const bool  entered = platform::inputText(tr(Str::NewName), tr(Str::Rename), 200, text);

        hidScanInput();
        _ignoreTouch = true;
        text = typedBaseName(text);
        if (!entered || text == file.base)
            return;
        file.base = text;

        NameError error = checkBaseName(text);

        if (error == NameError::None)
            error = checkPluginPathLength(file, _installer.layout().plugins);
        if (error != NameError::None)
            showFileError(error == NameError::Bad ? FileStatus::BadName : FileStatus::TooLong, file.path());
        else
            runMove(file.path());
    }

    void App::askEnable()
    {
        Busy            busy;
        PluginFileName  file;

        splitPluginPath(_target.path, file);
        busy.title = file.name();
        file.suffix.clear();
        busy.label = Str::CheckingSd;
        busy.after = [this, name = file.name(), to = file.path()]
        {
            if (_fileCheck.status != FileStatus::Ok)
                showFileError(_fileCheck.status, _target.path);
            else if (_fileCheck.others.empty())
                runMove(to);
            else
                showMessage(name, Color::Ink, { { tr(Str::EnableOthers) + "\n" + joinLines(_fileCheck.others), Color::Warn } }, tr(Str::Enable), [this, to] { runMove(to); });
        };
        startJob(std::move(busy), [this] { _fileCheck = _installer.checkFile(_target.path, _target.size); });
    }

    void App::runMove(const std::string &to)
    {
        Busy busy;

        busy.title = _target.path.substr(_target.path.rfind('/') + 1);
        busy.label = Str::Working;
        busy.after = [this]
        {
            if (_fileResult.status != FileStatus::Ok)
            {
                showFileError(_fileResult.status, _fileResult.path);
                return;
            }
            closeActions();
            selectFile(_fileResult.path);
        };
        startJob(std::move(busy), [this, to]
        {
            _fileResult = _installer.moveFile(_target.path, to, _target.size);
            syncScan(folderOf(to));
        });
    }

    void App::askDelete()
    {
        Busy busy;

        busy.title = _target.path.substr(_target.path.rfind('/') + 1);
        busy.label = Str::CheckingSd;
        busy.after = [this, name = busy.title]
        {
            if (_fileCheck.status != FileStatus::Ok)
            {
                showFileError(_fileCheck.status, _target.path);
                return;
            }

            std::vector<std::pair<std::string, Color>>  notes = { { name, Color::Ink }, { shownPath(_target.path), Color::Dim } };
            const bool                                  isOwned = _fileCheck.isOwned();

            if (isOwned)
                notes.push_back({ tr(Str::DeleteOwned), Color::Warn });
            notes.push_back({ tr(Str::CannotUndo), Color::Warn });
            showMessage(tr(Str::DeleteQuestion), Color::Ink, notes, tr(Str::Delete), [this, isOwned] { runDelete(isOwned); }, DialogButton::Cancel);
        };
        startJob(std::move(busy), [this] { _fileCheck = _installer.checkFile(_target.path, _target.size); });
    }

    void App::runDelete(bool isOwned)
    {
        Busy busy;

        busy.title = _target.path.substr(_target.path.rfind('/') + 1);
        busy.label = Str::Removing;
        busy.after = [this, name = busy.title]
        {
            if (_deleteResult.status != FileStatus::Ok)
                showFileError(_deleteResult.status, _target.path);
            else if (_deleteResult.removedEntry)
            {
                _removeResult = _deleteResult.removal;
                showRemoval(name);
            }
            else
            {
                closeActions();
                showMessage(tr(Str::Deleted), Color::Ok, { { name, Color::Ink } });
            }
        };
        startJob(std::move(busy), [this, isOwned]
        {
            _deleteResult = _installer.deleteFile(_target.path, _target.size, isOwned);
            syncScan(folderOf(_target.path));
        });
    }

    void App::showFileError(FileStatus status, const std::string &path)
    {
        Str text = Str::ChangeFailed;

        switch (status)
        {
            case FileStatus::Ok:                return;
            case FileStatus::NotReady:          text = Str::RecordUnreadable; break;
            case FileStatus::Missing:           text = Str::FileNotFound; break;
            case FileStatus::Changed:           text = Str::FileChanged; break;
            case FileStatus::Exists:            text = Str::FileExists; break;
            case FileStatus::BadName:           text = Str::BadName; break;
            case FileStatus::TooLong:           text = Str::NameTooLong; break;
            case FileStatus::Failed:            text = Str::ChangeFailed; break;
            case FileStatus::RollbackFailed:    text = Str::RollbackFailed; break;
        }
        if (status == FileStatus::Missing || status == FileStatus::Changed || status == FileStatus::RollbackFailed)
        {
            syncScan(folderOf(_target.path));
            closeActions();
        }
        showMessage(tr(Str::CouldNotChange), Color::Warn, { { tr(text), Color::Ink }, { shownPath(path), Color::Dim } });
    }

    void App::updateDialog()
    {
        const bool  question = !_dialog.accept.empty();
        const Navigation way = navigate(padState(_input), _dialog.body.lines.size() > static_cast<size_t>(kDialogLines));

        scrollArticle(_dialog.body, kDialogLines, way.scroll);
        if (question)
            _dialog.focus = moveFocus(_dialog.focus, way.move);

        const DialogButton  button = pressedButton(question, _dialog.focus, _input.pressed(KEY_A), _input.pressed(KEY_B));
        const bool          close = button == DialogButton::Cancel || _input.tappedIn(10, question ? 52 : 8, kBottomWidth - 20, 36);
        const bool          accept = !close && question && (button == DialogButton::Accept || _input.tappedIn(10, 8, kBottomWidth - 20, 36));

        if (!accept && !close)
            return;

        const std::function<void()> action = accept ? std::move(_dialog.onAccept) : nullptr;

        _dialog = Dialog();
        if (action)
            action();
    }

    void App::updateBusy()
    {
        if (_worker.finished())
        {
            const std::function<void()> after = std::move(_busy.after);

            _worker.wait();
            _busy = Busy();
            aptSetSleepAllowed(true);
            aptSetHomeAllowed(true);
            if (after)
                after();
            return;
        }
        _busy.isVisible = _busy.isVisible || tickMs() - _busy.since >= kQuietTime;
        _sd.progress().read(_progress);
        _rate.update(tickMs(), _progress);
        if (!_busy.isVisible)
            return;
        if (_busy.canCancel && (_input.pressed(KEY_B) || _input.tappedIn(10, 8, kBottomWidth - 20, 36)))
            _transfer.cancel = true;
    }

    void App::update()
    {
        if (_busy.active)
            updateBusy();
        else if (_dialog.open)
            updateDialog();
        else
            switch (_screens.back())
            {
                case Screen::Home:    updateHome(); break;
                case Screen::Plugins: updatePlugins(); break;
                case Screen::Search:  updateSearch(); break;
                case Screen::Detail:  updateDetail(); break;
                case Screen::Versions: updateVersions(); break;
                case Screen::Settings: updateSettings(); break;
                case Screen::Languages: updateLanguages(); break;
                case Screen::Themes:  updateThemes(); break;
                case Screen::Switch:  updateSwitch(); break;
                case Screen::Actions: updateActions(); break;
                case Screen::More:    updateMore(); break;
                case Screen::Qr:      updateQr(); break;
                case Screen::Choose:  updateChoose(); break;
                case Screen::Cheat:   updateCheat(); break;
                case Screen::Codes:   updateCodes(); break;
                case Screen::CodeText: updateCodeText(); break;
                case Screen::PlaceCheat: updatePlaceCheat(); break;
                case Screen::CheatGames: updateCheatGames(); break;
                case Screen::ManageCheats: updateManage(); break;
                case Screen::CheatActions: updateCheatActions(); break;
            }
        if (_needsCatalog && !_busy.active && !_dialog.open && !_quit)
        {
            _needsCatalog = false;
            loadCatalog(false);
        }
        else if (_needsReplies && !_busy.active && !_dialog.open && !_quit)
        {
            _needsReplies = false;
            if (!_settings.repliesSeen.empty() && !_token.empty() && !requestPage().empty())
                loadReplies(false);
        }
    }
}
