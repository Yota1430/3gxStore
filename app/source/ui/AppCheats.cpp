#include "ui/App.hpp"
#include "core/PluginFile.hpp"
#include "core/SafePath.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>

namespace ui
{
    using namespace core;

    static constexpr float  kPad = 10, kHeader = 27, kLineHeight = 18;
    static constexpr int    kNoteLines = 8;

    static std::string codeCount(size_t count) { return countText(count, Str::CodeOne, Str::CodeMany); }

    static std::string stampNow()
    {
        const time_t    now = time(nullptr);
        const struct tm *local = localtime(&now);
        char            buffer[32];

        if (local == nullptr || std::strftime(buffer, sizeof(buffer), "%Y-%m-%d_%H%M%S", local) == 0)
            return "2000-01-01_000000";
        return buffer;
    }

    static std::string backupTitle(const std::string &name)
    {
        if (!isCheatStamp(name))
            return name;
        return dateText(name.substr(0, 10)) + " " + name.substr(11, 2) + ":" + name.substr(13, 2) + ":" + name.substr(15, 2) + (name.size() > 17 ? " (" + name.substr(18) + ")" : "");
    }

    static Str cheatError(CheatStatus status)
    {
        switch (status)
        {
            case CheatStatus::Missing:          return Str::FileNotFound;
            case CheatStatus::TooLarge:         return Str::CheatTooLarge;
            case CheatStatus::ReadFailed:       return Str::SdRead;
            case CheatStatus::RestoreFailed:    return Str::CheatRestoreFailed;
            case CheatStatus::BadName:          return Str::BadName;
            case CheatStatus::NameTaken:        return Str::CheatNameTaken;
            default:                            return Str::SdWrite;
        }
    }

    const CheatEntry &App::shownCheat() const { return _catalog.cheats[_cheat]; }

    size_t App::manageRows() const { return slotCount() != 0 ? 1 : 0; }

    void App::refreshCheats()
    {
        const std::string   &titleId = _cheatTitle;
        CheatFile           file;
        const CheatStatus   status = _cheats.load(titleId, file);

        _currentCheats = CurrentCheats();
        _currentCheats.exists = status != CheatStatus::Ok || file.exists;
        _currentCheats.isReadable = status == CheatStatus::Ok && isReadableCheats(file.text);
        _currentCheats.isHidden = _sd.type("sdmc:/luma/titles/" + titleId + "/cheats.txt") == EntryType::File;
        _currentCheats.name = _cheats.currentName(titleId);
        if (!_sd.size(_cheats.target(titleId), _currentCheats.size))
            _currentCheats.size = 0;
        if (_currentCheats.isReadable)
            _currentCheats.codes = readCheats(file.text).codes.size();
        if (_cheats.list(titleId, _cheatBackups) != CheatStatus::Ok)
            _cheatBackups.clear();
    }

    void App::showCheatTab(bool isCheats)
    {
        const Game &game = _catalog.games[_game];

        _showsCheats = isCheats && !game.cheats.empty();
        if (_showsCheats)
        {
            _cheatTitle = game.titleId;
            refreshCheats();
        }

        const float top = 29 + (game.cheats.empty() ? 0 : kOrderHeight);

        _pluginList.place(top, kHeight - top - 26, 31);
        _pluginList.reset(static_cast<int>(_showsCheats ? game.cheats.size() + manageRows() : game.plugins.size()));
    }

    void App::updateCheatList()
    {
        const Game &game = _catalog.games[_game];

        if (_input.pressed(KEY_B))
            back();
        else if (operateList(_pluginList, _input) && _pluginList.count > 0)
        {
            const size_t index = static_cast<size_t>(_pluginList.selected);

            if (index < manageRows())
                openManage(game.titleId);
            else
                openCheat(game.cheats[index - manageRows()]);
        }
    }

    void App::openCheat(size_t index)
    {
        const float width = kTopWidth - kPad * 2;

        _cheat = index;

        const CheatEntry    &cheat = shownCheat();
        const size_t        scheme = cheat.source.find("://");

        _article = Article();
        addText(_article, width, dateText(cheat.date) + "  " + codeCount(cheat.codes), Color::Ink);
        addText(_article, width, fill(Str::Source, cheat.source.substr(scheme == std::string::npos ? 0 : scheme + 3)), Color::Ink);
        if (cheat.removed != 0)
            addText(_article, width, fill(Str::CheatRemoved, std::to_string(cheat.removed)), Color::Ink);
        addText(_article, width, tr(Str::CheatOnline), Color::Warn);
        if (!cheat.permission.shown().empty())
            addText(_article, width, fill(Str::Redistribution, cheat.permission.shown()), Color::Dim);
        if (!cheat.description.shown().empty())
        {
            addText(_article, width, "", Color::Ink);
            addText(_article, width, cheat.description.shown(), Color::Ink);
        }
        _cheatList.place(0, kHeight - 26, 31);
        _cheatList.reset(2);
        _screens.push_back(Screen::Cheat);
    }

    void App::updateCheat()
    {
        const Navigation way = navigate(padState(_input), _article.lines.size() > static_cast<size_t>(kDetailLines));

        scrollArticle(_article, kDetailLines, way.scroll);
        if (_input.pressed(KEY_B))
            back();
        else if (operateList(_cheatList, _input))
        {
            if (_cheatList.selected == 0)
                fetchCheat([this] { placeCheat(); });
            else
                fetchCheat([this] { openCodes(shownCheat().name.shown(), _cheatText); });
        }
    }

    void App::fetchCheat(std::function<void()> after)
    {
        const CheatEntry &cheat = shownCheat();

        if (_cheatTextId == cheat.sha256)
        {
            after();
            return;
        }

        Busy busy;

        busy.title = cheat.name.shown();
        busy.label = Str::Downloading;
        busy.canCancel = true;
        busy.after = [this, after = std::move(after)]
        {
            if (_netResult.status == platform::NetStatus::Ok)
                after();
            else if (_netResult.status == platform::NetStatus::Cancelled)
                showMessage(tr(Str::CanceledShort), Color::Ink, { { tr(Str::NothingChanged), Color::Ink } });
            else
                showMessage(tr(Str::CheatGetFailed), Color::Warn, { { _netResult.status == platform::NetStatus::Mismatch ? tr(Str::Mismatch) : _netResult.message, Color::Ink } });
        };
        startJob(std::move(busy), [this, url = cheat.url, wanted = cheat.sha256, size = cheat.size]
        {
            const std::string   path = _installer.layout().temp() + "/cheat.part";
            std::string         sha256;
            uint32_t            got = 0;

            _cheatTextId.clear();
            _cheatText.clear();
            _installer.cleanTemp();
            _sd.progress().begin(Str::Downloading, Unit::Download, size);
            _netResult = platform::HttpClient().getFile(url, path, size, _transfer);
            if (_netResult.status == platform::NetStatus::Ok)
            {
                if (!_sd.hash(path, sha256, got))
                    _netResult = { platform::NetStatus::Failed, tr(Str::SdRead) };
                else if (got != size || sha256 != wanted)
                    _netResult = { platform::NetStatus::Mismatch, "" };
                else if (!_sd.readText(path, _cheatText, kMaxCheatSize) || !isReadableCheats(_cheatText))
                    _netResult = { platform::NetStatus::Failed, tr(Str::SdRead) };
                else
                    _cheatTextId = wanted;
            }
            _installer.cleanTemp();
        });
    }

    void App::placeCheat()
    {
        const std::string   &titleId = _catalog.games[_game].titleId;
        CheatFile           current;
        const CheatStatus   status = _cheats.load(titleId, current);

        refreshCheats();
        _placeStamp = stampNow();
        _keptName.clear();
        if (status == CheatStatus::Ok && !current.exists)
        {
            writeCheat(false);
            return;
        }
        if (status != CheatStatus::Ok && status != CheatStatus::TooLarge)
        {
            showMessage(tr(Str::CouldNotInstall), Color::Warn, { { tr(cheatError(status)), Color::Ink } });
            return;
        }
        if (_currentCheats.isReadable && hasCheats(current.text, _cheatText))
        {
            showMessage(tr(Str::CheatAlready), Color::Ink, { { shownPath(_cheats.target(titleId)), Color::Dim } });
            return;
        }
        _placeWays.clear();
        if (_currentCheats.isReadable && current.text.size() + _cheatText.size() + 64 <= kMaxCheatSize)
            _placeWays.push_back(PlaceWay::Add);
        _placeWays.push_back(PlaceWay::Replace);
        _placeWays.push_back(PlaceWay::Name);
        _placeWays.push_back(PlaceWay::Cancel);
        _placeList.place(0, kHeight - 26, 31);
        _placeList.reset(static_cast<int>(_placeWays.size()));
        _screens.push_back(Screen::PlaceCheat);
    }

    void App::updatePlaceCheat()
    {
        if (_input.pressed(KEY_B))
            back();
        else if (operateList(_placeList, _input))
        {
            const PlaceWay way = _placeWays[static_cast<size_t>(_placeList.selected)];

            if (way == PlaceWay::Name)
            {
                askKeptName();
                return;
            }
            back();
            if (way != PlaceWay::Cancel)
                writeCheat(way == PlaceWay::Add);
        }
    }

    void App::writeCheat(bool isAdded)
    {
        Busy busy;

        busy.title = shownCheat().name.shown();
        busy.label = Str::Installing;
        busy.after = [this]
        {
            const std::string                           &titleId = _catalog.games[_game].titleId;
            std::vector<std::pair<std::string, Color>>  notes;

            showCheatTab(true);
            if (_cheatStatus != CheatStatus::Ok)
            {
                showMessage(tr(Str::CouldNotInstall), Color::Warn, { { tr(cheatError(_cheatStatus)), Color::Ink } });
                return;
            }
            notes.push_back({ shownCheat().name.shown(), Color::Ink });
            notes.push_back({ gameName(titleId, titleId), Color::Ink });
            notes.push_back({ shownPath(_cheats.target(titleId)) + "  " + codeCount(_currentCheats.codes), Color::Dim });
            notes.push_back({ tr(Str::CheatHowTo), Color::Ink });
            if (!_cheatFits)
                notes.push_back({ tr(Str::CheatTooMany), Color::Warn });
            if (_currentCheats.isHidden)
                notes.push_back({ tr(Str::CheatLumaFirst) + "\n/luma/titles/" + titleId + "/cheats.txt", Color::Warn });
            showMessage(tr(Str::Installed), Color::Ok, notes);
        };
        startJob(std::move(busy), [this, isAdded, titleId = _catalog.games[_game].titleId]
        {
            std::string text = _cheatText;
            CheatNames  names;

            names.kept = keptName(isAdded ? PlaceWay::Add : PlaceWay::Replace);
            names.written = isAdded ? _currentCheats.name : cheatBaseName(shownCheat().name.shown());
            if (names.kept == _placeStamp)
                names.kept.clear();

            if (isAdded)
            {
                CheatFile current;

                _cheatStatus = _cheats.load(titleId, current);
                if (_cheatStatus != CheatStatus::Ok)
                    return;
                text = joinCheats(current.text, _cheatText);
            }
            _cheatStatus = _cheats.write(titleId, text, _placeStamp, names);
            _cheatFits = readCheats(text).fitsRosalina;
        });
    }

    std::string App::keptName(PlaceWay way) const
    {
        if (!_keptName.empty())
            return _keptName;
        return way == PlaceWay::Add || _currentCheats.name.empty() ? _placeStamp : _currentCheats.name;
    }

    App::PlaceWay App::shownWay() const
    {
        return _placeWays[static_cast<size_t>(_placeList.selected)] == PlaceWay::Add ? PlaceWay::Add : PlaceWay::Replace;
    }

    bool App::enterCheatName(std::string &name)
    {
        std::string text = name;
        const bool  entered = platform::inputText(tr(Str::NewName), tr(Str::Rename), 100, text);

        hidScanInput();
        _ignoreTouch = true;
        if (text.size() > 4 && toLowerAscii(text.substr(text.size() - 4)) == ".txt")
            text.erase(text.size() - 4);
        if (!entered || text == name)
            return false;

        const CheatStatus status = _cheats.checkName(_cheatTitle, text);

        if (status != CheatStatus::Ok)
        {
            showMessage(tr(Str::CouldNotChange), Color::Warn, { { tr(cheatError(status)), Color::Ink }, { text, Color::Dim } });
            return false;
        }
        name = text;
        return true;
    }

    void App::askKeptName()
    {
        std::string name = keptName(PlaceWay::Replace);

        if (enterCheatName(name))
            _keptName = name;
    }

    bool App::listCheatGames()
    {
        std::vector<CheatGame>  games;
        const CheatStatus       status = _cheats.games(games);

        _cheatGames.clear();
        for (const CheatGame &found : games)
        {
            const Game *known = _catalog.findGame(found.titleId);

            _cheatGames.emplace_back();
            _cheatGames.back().count = found.count;
            if (known != nullptr)
                _cheatGames.back().game = *known;
            else
            {
                _cheatGames.back().game.titleId = found.titleId;
                _cheatGames.back().game.id = std::strtoull(found.titleId.c_str(), nullptr, 16);
                _cheatGames.back().game.name.en = found.titleId;
            }
        }
        std::stable_sort(_cheatGames.begin(), _cheatGames.end(), [](const CheatGameRow &a, const CheatGameRow &b)
        {
            const bool knownA = a.game.name.en != a.game.titleId, knownB = b.game.name.en != b.game.titleId;

            return knownA != knownB ? knownA : a.game.name.shown() < b.game.name.shown();
        });
        return status == CheatStatus::Ok;
    }

    void App::openCheatGames()
    {
        const bool isComplete = listCheatGames();

        if (_cheatGames.empty())
        {
            showMessage(tr(Str::CheatManage), Color::Ink, { { tr(isComplete ? Str::CheatNone : Str::SdRead), Color::Ink } });
            return;
        }
        _cheatGameList.place(0, kHeight - 26, 39);
        _cheatGameList.reset(static_cast<int>(_cheatGames.size()));
        _screens.push_back(Screen::CheatGames);
        if (!isComplete)
            showMessage(tr(Str::CheatManage), Color::Warn, { { tr(Str::SdRead), Color::Ink } });
    }

    void App::updateCheatGames()
    {
        if (_input.pressed(KEY_B))
            back();
        else if (operateList(_cheatGameList, _input))
            openManage(_cheatGames[static_cast<size_t>(_cheatGameList.selected)].game.titleId);
    }

    const CheatBackup *App::shownSlot() const
    {
        const size_t index = static_cast<size_t>(_manageList.selected), first = _currentCheats.exists ? 1 : 0;

        return index < first || index - first >= _cheatBackups.size() ? nullptr : &_cheatBackups[index - first];
    }

    std::string App::slotTitle(const CheatBackup *slot) const
    {
        const std::string &name = slot != nullptr ? slot->name : _currentCheats.name;

        return name.empty() ? tr(Str::CheatCurrent) : backupTitle(name);
    }

    void App::openManage(const std::string &titleId)
    {
        _cheatTitle = titleId;
        refreshCheats();
        _manageList.place(0, kHeight - 26, 31);
        _manageList.reset(static_cast<int>(slotCount()));
        _screens.push_back(Screen::ManageCheats);
        if (slotCount() == 0)
            closeManage();
    }

    void App::closeManage()
    {
        back();
        if (_screens.back() == Screen::Plugins)
            showCheatTab(true);
        else if (_screens.back() == Screen::CheatGames)
        {
            const int selected = _cheatGameList.selected;

            listCheatGames();
            _cheatGameList.reset(static_cast<int>(_cheatGames.size()));
            if (_cheatGames.empty())
            {
                back();
                return;
            }
            _cheatGameList.selected = std::min(selected, _cheatGameList.count - 1);
            _cheatGameList.showSelected();
        }
    }

    void App::selectSlot(const std::string &name, bool isCurrent)
    {
        const int first = _currentCheats.exists ? 1 : 0;

        _manageList.reset(static_cast<int>(slotCount()));
        for (size_t i = 0; !isCurrent && i < _cheatBackups.size(); i++)
            if (foldCase(_cheatBackups[i].name) == foldCase(name))
                _manageList.selected = static_cast<int>(i) + first;
        _manageList.showSelected();
    }

    void App::updateManage()
    {
        if (_input.pressed(KEY_B))
            closeManage();
        else if (operateList(_manageList, _input))
            openCheatActions();
    }

    void App::openCheatActions()
    {
        const bool isCurrent = shownSlot() == nullptr;

        _cheatActions = { CheatAction::Codes, isCurrent ? CheatAction::Disable : CheatAction::Enable, CheatAction::Rename, CheatAction::Delete };
        _cheatActionList.place(0, kHeight - 26, 31);
        _cheatActionList.reset(static_cast<int>(_cheatActions.size()));
        _screens.push_back(Screen::CheatActions);
    }

    void App::updateCheatActions()
    {
        if (_input.pressed(KEY_B))
        {
            back();
            return;
        }
        if (!operateList(_cheatActionList, _input))
            return;

        const CheatBackup   *slot = shownSlot();
        const bool          isCurrent = slot == nullptr;
        const std::string   name = isCurrent ? _currentCheats.name : slot->name;

        switch (_cheatActions[static_cast<size_t>(_cheatActionList.selected)])
        {
            case CheatAction::Codes:
            {
                CheatFile   file;
                CheatStatus status = isCurrent ? _cheats.load(_cheatTitle, file) : _cheats.loadBackup(_cheatTitle, name, file.text);

                if (isCurrent && status == CheatStatus::Ok && !file.exists)
                    status = CheatStatus::Missing;
                if (status == CheatStatus::Ok && isReadableCheats(file.text))
                    openCodes(slotTitle(slot), file.text);
                else
                    showMessage(slotTitle(slot), Color::Warn, { { tr(status == CheatStatus::Ok ? Str::CheatNotUtf8 : cheatError(status)), Color::Ink } });
                break;
            }
            case CheatAction::Enable:
                changeCheats([this, name](const std::string &titleId) { return _cheats.enable(titleId, name, stampNow()); }, name, true);
                break;
            case CheatAction::Disable:
            {
                const std::string stamp = stampNow();

                changeCheats([this, stamp](const std::string &titleId) { return _cheats.disable(titleId, stamp); }, name.empty() ? stamp : name, false);
                break;
            }
            case CheatAction::Rename:
                askSlotName();
                break;
            case CheatAction::Delete:
                showMessage(tr(Str::DeleteQuestion), Color::Ink, { { slotTitle(slot), Color::Ink }, { shownPath(isCurrent ? _cheats.target(_cheatTitle) : _cheats.stored(_cheatTitle, name)), Color::Dim }, { tr(Str::CannotUndo), Color::Warn } },
                            tr(Str::Delete), [this, name, isCurrent]
                            {
                                changeCheats([this, name, isCurrent](const std::string &titleId) { return isCurrent ? _cheats.removeCurrent(titleId) : _cheats.remove(titleId, name); }, "", true);
                            }, DialogButton::Cancel);
                break;
        }
    }

    void App::askSlotName()
    {
        const CheatBackup   *slot = shownSlot();
        const bool          isCurrent = slot == nullptr;
        const std::string   from = isCurrent ? _currentCheats.name : slot->name;
        std::string         to = from;

        if (enterCheatName(to))
            changeCheats([this, from, to, isCurrent](const std::string &titleId) { return isCurrent ? _cheats.renameCurrent(titleId, to) : _cheats.rename(titleId, from, to); }, to, isCurrent);
    }

    void App::changeCheats(std::function<CheatStatus(const std::string &)> change, const std::string &name, bool isCurrent)
    {
        Busy busy;

        busy.title = slotTitle(shownSlot());
        busy.label = Str::Working;
        busy.after = [this, name, isCurrent]
        {
            const int selected = _manageList.selected;

            back();
            refreshCheats();
            selectSlot(name, isCurrent);
            if (_cheatStatus != CheatStatus::Ok && slotCount() != 0)
            {
                _manageList.selected = std::min(selected, _manageList.count - 1);
                _manageList.showSelected();
            }
            if (slotCount() == 0)
                closeManage();
            if (_cheatStatus != CheatStatus::Ok)
                showMessage(tr(Str::CouldNotChange), Color::Warn, { { tr(cheatError(_cheatStatus)), Color::Ink } });
        };
        startJob(std::move(busy), [this, change = std::move(change), titleId = _cheatTitle] { _cheatStatus = change(titleId); });
    }

    std::string App::rowName(const CheatRow &row) const
    {
        const std::string &name = row.isFolder ? _codes.folders[row.index].name : _codes.codes[row.index].name;

        return name.empty() ? tr(Str::CodeNoName) : name;
    }

    std::string App::folderText(size_t folder) const
    {
        std::string out;

        for (size_t i : folderPath(_codes, folder))
            out += (out.empty() ? "" : " > ") + rowName({ true, i });
        return out;
    }

    void App::openCodes(const std::string &title, const std::string &text)
    {
        _codes = readCheats(text);
        _codesTitle = title;
        _codeQuery.clear();
        _codeList.place(0, kHeight - 26, 26);
        _screens.push_back(Screen::Codes);
        showFolder(0);
    }

    void App::showCodeRows(std::vector<CheatRow> rows, int selected)
    {
        _codeRows = std::move(rows);
        _codeList.reset(static_cast<int>(_codeRows.size()));
        _codeList.selected = selected;
        _codeList.showSelected();
        _shownCode = -1;
        layoutCode();
    }

    void App::showFolder(size_t folder, size_t from)
    {
        std::vector<CheatRow>   rows = folderRows(_codes, folder);
        const auto              found = std::find_if(rows.begin(), rows.end(), [&](const CheatRow &row) { return row.isFolder && row.index == from; });
        const int               selected = found == rows.end() ? 0 : static_cast<int>(found - rows.begin());

        _codeFolder = folder;
        showCodeRows(std::move(rows), selected);
    }

    void App::askCodeSearch()
    {
        std::string text = _codeQuery;

        if (platform::inputText(tr(Str::CodeSearchHint), tr(Str::KeyboardSearch), 40, text))
        {
            text = cleanText(text, 40);
            if (_codeQuery.empty())
                _codeReturn = _codeList.selected;
            if (foldForSearch(text).empty())
                endCodeSearch();
            else
            {
                _codeQuery = text;
                showCodeRows(searchCheats(_codes, _codeQuery));
            }
        }
        hidScanInput();
        _ignoreTouch = true;
    }

    void App::endCodeSearch()
    {
        if (_codeQuery.empty())
            return;
        _codeQuery.clear();
        showCodeRows(folderRows(_codes, _codeFolder), _codeReturn);
    }

    void App::layoutCode()
    {
        const float width = kTopWidth - kPad * 2;

        if (_codeList.selected == _shownCode)
            return;
        _shownCode = _codeList.selected;
        _article = Article();
        if (_codeRows.empty())
        {
            if (!_codeQuery.empty())
                addText(_article, width, fill(Str::Quoted, _codeQuery) + "\n" + tr(Str::NoResults), Color::Ink);
            return;
        }

        const CheatRow      &row = _codeRows[static_cast<size_t>(_shownCode)];
        const std::string   path = folderText(row.isFolder ? _codes.folders[row.index].parent : _codes.codes[row.index].folder);
        const std::string   &note = row.isFolder ? _codes.folders[row.index].note : _codes.codes[row.index].note;

        if (!path.empty())
            addText(_article, width, path, Color::Dim);
        addText(_article, width, rowName(row), Color::Ink);
        addText(_article, width, row.isFolder ? codeCount(_codes.folders[row.index].codes) : countText(_codes.codes[row.index].lines, Str::CodeLineOne, Str::CodeLineMany), Color::Dim);
        if (!note.empty())
        {
            addText(_article, width, "", Color::Ink);
            addText(_article, width, note, Color::Ink);
        }
    }

    void App::updateCodes()
    {
        const Navigation way = navigate(padState(_input), _article.lines.size() > static_cast<size_t>(kNoteLines));

        scrollArticle(_article, kNoteLines, way.scroll);
        if (_input.pressed(KEY_B))
        {
            if (!_codeQuery.empty())
                endCodeSearch();
            else if (_codeFolder != 0)
                showFolder(_codes.folders[_codeFolder].parent, _codeFolder);
            else
                closeCodes();
            return;
        }
        if (_input.pressed(KEY_Y))
        {
            askCodeSearch();
            return;
        }

        const bool isChosen = operateList(_codeList, _input);

        layoutCode();
        if (isChosen)
        {
            const CheatRow row = _codeRows[static_cast<size_t>(_codeList.selected)];

            if (row.isFolder)
            {
                _codeQuery.clear();
                showFolder(row.index);
            }
            else
                openCodeText(_codes.codes[row.index]);
        }
    }

    void App::closeCodes()
    {
        back();
        _codes = CheatSummary();
        _codeRows.clear();
        if (_screens.back() == Screen::Cheat)
        {
            const int selected = _cheatList.selected;

            back();
            openCheat(_cheat);
            _cheatList.selected = selected;
        }
    }

    void App::openCodeText(const CheatCode &code)
    {
        _codeLines.clear();
        for (size_t pos = 0; pos <= code.text.size();)
        {
            const size_t end = std::min(code.text.find('\n', pos), code.text.size());

            _codeLines.push_back(code.text.substr(pos, end - pos));
            pos = end + 1;
        }
        _lineList.place(0, kHeight - 26, 20);
        _lineList.reset(static_cast<int>(_codeLines.size()));
        _screens.push_back(Screen::CodeText);
    }

    void App::updateCodeText()
    {
        const Navigation way = navigate(padState(_input), _article.lines.size() > static_cast<size_t>(kNoteLines));

        scrollArticle(_article, kNoteLines, way.scroll);
        if (_input.pressed(KEY_B))
        {
            back();
            _codeLines.clear();
        }
        else
            operateList(_lineList, _input);
    }

    void App::drawCheatListTop()
    {
        const Game      &game = _catalog.games[_game];
        const size_t    index = static_cast<size_t>(_pluginList.selected);
        const float     width = kTopWidth - kPad * 2;
        float           y = kHeader + 8;

        drawTopHeader(game.name.shown(), countText(game.cheats.size(), Str::TextOne, Str::TextMany));
        if (index < manageRows())
        {
            drawCurrentCheats();
            return;
        }

        const CheatEntry &cheat = _catalog.cheats[game.cheats[index - manageRows()]];

        _canvas.textFit(kPad, y, 26, width, cheat.name.shown(), kBig, Color::Ink);
        y += 26;
        _canvas.text(kPad, y, kLineHeight, codeCount(cheat.codes) + "  " + sizeText(cheat.size), kNormal, Color::Ink);
        _canvas.text(kTopWidth - kPad, y, kLineHeight, dateText(cheat.date), kNormal, Color::Dim, Align::Right);
        y += kLineHeight + 8;
        for (const std::string &line : wrapText(cheat.description.shown(), width, _canvas.measure(kNormal)))
        {
            if (y + kLineHeight > kHeight - 4)
                break;
            _canvas.text(kPad, y, kLineHeight, line, kNormal, Color::Ink);
            y += kLineHeight;
        }
    }

    void App::drawCurrentCheats()
    {
        const float width = kTopWidth - kPad * 2;
        float       y = kHeader + 8;

        _canvas.textFit(kPad, y, 26, width, _currentCheats.exists ? slotTitle(nullptr) : tr(Str::CheatManaged), kBig, Color::Ink);
        y += 26;
        _canvas.textFit(kPad, y, kLineHeight, width, shownPath(_cheats.target(_cheatTitle)), kNormal, Color::Dim);
        y += kLineHeight;
        if (!_currentCheats.exists)
            _canvas.text(kPad, y, kLineHeight, tr(Str::Disabled), kNormal, Color::Warn);
        else if (_currentCheats.isReadable)
            _canvas.text(kPad, y, kLineHeight, codeCount(_currentCheats.codes) + "  " + sizeText(_currentCheats.size), kNormal, Color::Ink);
        else
            _canvas.textFit(kPad, y, kLineHeight, width, tr(Str::CheatNotUtf8), kNormal, Color::Warn);
    }

    void App::drawManageTop()
    {
        const float         width = kTopWidth - kPad * 2;
        const CheatBackup   *slot = shownSlot();
        const bool          isCurrent = slot == nullptr;
        float               y = kHeader + 8;
        const auto          write = [&](const std::string &text, Color color)
        {
            for (const std::string &line : wrapText(text, width, _canvas.measure(kNormal)))
            {
                _canvas.text(kPad, y, kLineHeight, line, kNormal, color);
                y += kLineHeight;
            }
        };

        drawTopHeader(gameName(_cheatTitle, _cheatTitle), countText(slotCount(), Str::TextOne, Str::TextMany));
        _canvas.textFit(kPad, y, 26, width, slotTitle(slot), kBig, Color::Ink);
        y += 26;
        write(shownPath(isCurrent ? _cheats.target(_cheatTitle) : _cheats.stored(_cheatTitle, slot->name)), Color::Dim);
        write(isCurrent && _currentCheats.isReadable ? codeCount(_currentCheats.codes) + "  " + sizeText(_currentCheats.size) : sizeText(isCurrent ? _currentCheats.size : slot->size), Color::Ink);
        write(tr(isCurrent ? Str::Enabled : Str::Disabled), isCurrent ? Color::Ink : Color::Warn);
        y += 8;
        if (isCurrent && _currentCheats.isHidden)
            write(tr(Str::CheatLumaFirst) + "\n/luma/titles/" + _cheatTitle + "/cheats.txt", Color::Warn);
        else if (slotCount() > 1)
            write(tr(Str::CheatOneActive), Color::Dim);
    }

    void App::drawCheatRowTop()
    {
        float y = kHeader + 8;

        _canvas.textFit(kPad, y, 26, kTopWidth - kPad * 2, tr(Str::CheatManage), kBig, Color::Ink);
        y += 26 + 4;
        for (const std::string &line : wrapText(tr(Str::CheatManageNote), kTopWidth - kPad * 2, _canvas.measure(kNormal)))
        {
            _canvas.text(kPad, y, kLineHeight, line, kNormal, Color::Ink);
            y += kLineHeight;
        }
        if (_scan.files.empty())
            _canvas.text(kPad, y + 12, kLineHeight, tr(_scanned ? Str::NoFiles : Str::ScanCanceled), kNormal, Color::Dim);
    }

    void App::drawCheatGamesTop()
    {
        const CheatGameRow &row = _cheatGames[static_cast<size_t>(_cheatGameList.selected)];

        drawTopHeader(tr(Str::CheatManage), countText(_cheatGames.size(), Str::GameOne, Str::GameMany));
        drawIcon(kPad, kHeader + 8, 48, row.game);

        const float left = kPad + 48 + 10;
        float       y = kHeader + 8;

        for (const std::string &line : wrapText(row.game.name.shown(), kTopWidth - kPad - left, _canvas.measure(kBig)))
        {
            _canvas.text(left, y, 26, line, kBig, Color::Ink);
            y += 26;
        }
        _canvas.text(left, y, kLineHeight, countText(row.count, Str::TextOne, Str::TextMany) + "   ID: " + row.game.titleId, kNormal, Color::Dim);
    }

    void App::drawCheatGamesBottom()
    {
        for (int i = 0; i < _cheatGameList.count; i++)
        {
            const CheatGameRow  &row = _cheatGames[static_cast<size_t>(i)];
            float               y;

            if (_cheatGameList.row(i, y))
                drawRow(y, _cheatGameList.rowHeight, i == _cheatGameList.selected, row.game.name.shown(), countText(row.count, Str::TextOne, Str::TextMany), &row.game);
        }
        drawScrollbar(_cheatGameList);
        drawFooter(kBottomWidth, tr(Str::FooterSelect));
    }

    void App::drawCheatListBottom()
    {
        const Game &game = _catalog.games[_game];

        for (int i = 0; i < _pluginList.count; i++)
        {
            const size_t    index = static_cast<size_t>(i);
            float           y;

            if (!_pluginList.row(i, y))
                continue;
            if (index < manageRows())
                drawRow(y, _pluginList.rowHeight, i == _pluginList.selected, tr(Str::CheatManaged), countText(slotCount(), Str::TextOne, Str::TextMany));
            else
            {
                const CheatEntry &cheat = _catalog.cheats[game.cheats[index - manageRows()]];

                drawRow(y, _pluginList.rowHeight, i == _pluginList.selected, cheat.name.shown(), codeCount(cheat.codes));
            }
        }
    }

    void App::drawCheatTop()
    {
        drawTopHeader(shownCheat().name.shown(), sizeText(shownCheat().size));
        drawArticle(_article, kHeader + 8, kDetailLines);
        if (_article.lines.size() > static_cast<size_t>(kDetailLines))
            drawFooter(kTopWidth, tr(Str::FooterScroll));
    }

    void App::drawCodesTop()
    {
        drawTopHeader(_codesTitle, codeCount(_codes.codes.size()));
        drawArticle(_article, kHeader + 8, kNoteLines);
        if (_article.lines.size() > static_cast<size_t>(kNoteLines))
            drawFooter(kTopWidth, tr(Str::FooterScroll));
    }

    void App::drawCodesBottom()
    {
        const bool hasFolders = std::any_of(_codeRows.begin(), _codeRows.end(), [](const CheatRow &row) { return row.isFolder; });

        for (int i = 0; i < _codeList.count; i++)
        {
            float y;

            if (!_codeList.row(i, y))
                continue;

            const CheatRow  &row = _codeRows[static_cast<size_t>(i)];
            const bool      selected = i == _codeList.selected;
            const float     height = _codeList.rowHeight, left = kPad + (hasFolders ? 22 : 0);
            const float     right = drawRowBase(y, height, selected, row.isFolder ? codeCount(_codes.folders[row.index].codes) : "", Color::Dim);

            if (row.isFolder)
            {
                const Color color = selected ? Color::OnAccent : Color::Dim;

                _canvas.rect(kPad, y + 6, 7, 3, color);
                _canvas.rect(kPad, y + 8, 15, 10, color);
            }
            _canvas.textFit(left, y, height - 1, right - left, rowName(row), kNormal, selected ? Color::OnAccent : Color::Ink);
        }
        drawScrollbar(_codeList);
        drawFooter(kBottomWidth, tr(_codeQuery.empty() ? Str::CodesFooter : Str::CodeSearchFooter));
    }

    void App::drawCodeTextBottom()
    {
        for (int i = 0; i < _lineList.count; i++)
        {
            float y;

            if (!_lineList.row(i, y))
                continue;

            const std::string   &line = _codeLines[static_cast<size_t>(i)];
            const bool          selected = i == _lineList.selected;
            const float         right = drawRowBase(y, _lineList.rowHeight, selected, std::to_string(i + 1), Color::Dim);
            const size_t        second = line.find_first_not_of(" \t", 8);
            const Color         color = selected ? Color::OnAccent : Color::Ink;

            _canvas.text(kPad, y, _lineList.rowHeight - 1, line.substr(0, 8), kNormal, color);
            _canvas.textFit(kPad + 100, y, _lineList.rowHeight - 1, right - kPad - 100, line.substr(second), kNormal, color);
        }
        drawScrollbar(_lineList);
        drawFooter(kBottomWidth, tr(Str::FooterBack));
    }

    void App::drawPlaceTop()
    {
        const float width = kTopWidth - kPad * 2;
        float       y = kHeader + 8 + 26 + kLineHeight * 3 + 8;

        drawTopHeader(tr(Str::Install), "");
        drawCurrentCheats();
        for (const std::string &line : wrapText(fill(Str::CheatKeptAs, backupTitle(keptName(shownWay()))), width, _canvas.measure(kNormal)))
        {
            _canvas.text(kPad, y, kLineHeight, line, kNormal, Color::Ink);
            y += kLineHeight;
        }
    }

    void App::drawNames(const ListView &list, const std::vector<std::string> &names, const std::vector<std::string> &rights)
    {
        for (int i = 0; i < list.count; i++)
        {
            const size_t    index = static_cast<size_t>(i);
            float           y;

            if (list.row(i, y))
                drawRow(y, list.rowHeight, i == list.selected, names[index], index < rights.size() ? rights[index] : "");
        }
        drawScrollbar(list);
        drawFooter(kBottomWidth, tr(Str::FooterSelect));
    }

    void App::drawCheatBottom() { drawNames(_cheatList, { tr(Str::Install), tr(Str::CheatShowCodes) }); }

    void App::drawPlaceBottom()
    {
        std::vector<std::string> names;

        for (PlaceWay way : _placeWays)
            names.push_back(tr(way == PlaceWay::Add ? Str::CheatAdd : way == PlaceWay::Replace ? Str::Replace : way == PlaceWay::Name ? Str::CheatKeptName : Str::Cancel));
        drawNames(_placeList, names);
    }

    void App::drawManageBottom()
    {
        const size_t first = _currentCheats.exists ? 1 : 0;

        for (int i = 0; i < _manageList.count; i++)
        {
            const size_t    index = static_cast<size_t>(i);
            const bool      isCurrent = index < first;
            float           y;

            if (_manageList.row(i, y))
                drawRow(y, _manageList.rowHeight, i == _manageList.selected, slotTitle(isCurrent ? nullptr : &_cheatBackups[index - first]),
                        sizeText(isCurrent ? _currentCheats.size : _cheatBackups[index - first].size), nullptr, isCurrent ? Color::Ok : Color::Ink);
        }
        drawScrollbar(_manageList);
        drawFooter(kBottomWidth, tr(Str::FooterSelect));
    }

    void App::drawCheatActionsBottom()
    {
        std::vector<std::string> names;

        for (CheatAction action : _cheatActions)
            names.push_back(tr(action == CheatAction::Codes ? Str::CheatShowCodes : action == CheatAction::Enable ? Str::Enable : action == CheatAction::Disable ? Str::Disable
                               : action == CheatAction::Rename ? Str::Rename : Str::Delete));
        drawNames(_cheatActionList, names);
    }
}
