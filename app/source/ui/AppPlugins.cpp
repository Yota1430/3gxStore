#include "core/Diagnosis.hpp"
#include "core/SafePath.hpp"
#include "ui/App.hpp"

#include <algorithm>

namespace ui
{
    using namespace core;

    static constexpr float kPad = 10, kHeader = 27, kLineHeight = 18;

    bool App::canChoose() const { return _running.isLuma() && _running.fork == ForkState::Absent; }

    std::string App::choiceName(const FoundPlugin &plugin) const
    {
        const InstalledEntry    *owner = _installer.ownerOf(plugin.path);
        PluginFileName          file;

        splitPluginPath(plugin.path, file);
        return owner != nullptr ? pluginName(owner->id, owner->name) + " (" + file.base + ")" : file.base;
    }

    int App::enabledChoices() const
    {
        return static_cast<int>(std::count_if(_choices.begin(), _choices.end(), [](const FoundPlugin &plugin)
        {
            PluginFileName file;

            return splitPluginPath(plugin.path, file) && !file.isDisabled();
        }));
    }

    size_t App::currentChoice() const
    {
        const int enabled = enabledChoices();

        if (enabled == 0)
            return _choices.size();
        for (size_t i = 0; enabled == 1 && i < _choices.size(); i++)
        {
            PluginFileName file;

            if (splitPluginPath(_choices[i].path, file) && !file.isDisabled())
                return i;
        }
        return _choices.size() + 1;
    }

    void App::openChoose(const std::string &titleId)
    {
        ScanResult found;

        refreshFolder(_sd, _installer.layout().folderOf(titleId), found);
        if (found.files.empty())
        {
            showMessage(tr(Str::ChoosePlugin), Color::Ink, { { tr(found.incomplete ? Str::SdRead : Str::ChooseNone), Color::Ink } });
            return;
        }
        _choices = std::move(found.files);
        _choiceTitle = titleId;
        _choiceList.place(0, kHeight - 26, 31);
        _choiceList.reset(static_cast<int>(_choices.size()) + 1);
        _choiceList.selected = static_cast<int>(currentChoice() <= _choices.size() ? currentChoice() : 0);
        _choiceList.showSelected();
        _screens.push_back(Screen::Choose);
    }

    void App::updateChoose()
    {
        if (_input.pressed(KEY_B))
            back();
        else if (operateList(_choiceList, _input))
        {
            const size_t selected = static_cast<size_t>(_choiceList.selected);

            if (selected == currentChoice())
                back();
            else
                runChoose(selected < _choices.size() ? _choices[selected].path : std::string());
        }
    }

    void App::runChoose(const std::string &path)
    {
        Busy busy;

        busy.title = tr(Str::ChoosePlugin);
        busy.label = Str::Working;
        busy.after = [this]
        {
            back();
            if (_screens.back() == Screen::Actions)
                closeActions();
            else
                selectTab(_tab);
            if (_fileResult.status != FileStatus::Ok)
                showFileError(_fileResult.status, _fileResult.path);
            else
                selectFile(_fileResult.path);
        };
        startJob(std::move(busy), [this, path]
        {
            const std::string folder = _installer.layout().folderOf(_choiceTitle);

            _fileResult = _installer.chooseFile(folder, path);
            syncScan(folder);
        });
    }

    void App::drawChooseTop()
    {
        const int   enabled = enabledChoices();
        const size_t current = currentChoice();
        float       y = kHeader + 8;

        drawTopHeader(tr(Str::ChoosePlugin), "");
        _canvas.textFit(kPad, y, 26, kTopWidth - kPad * 2, gameName(_choiceTitle, _choiceTitle), kBig, Color::Ink);
        y += 26 + 8;
        if (enabled > 1)
        {
            for (const std::string &line : wrapText(tr(Str::TroubleSeveral), kTopWidth - kPad * 2, _canvas.measure(kNormal)))
            {
                _canvas.text(kPad, y, kLineHeight, line, kNormal, Color::Warn);
                y += kLineHeight;
            }
        }
        else
            _canvas.textFit(kPad, y, kLineHeight, kTopWidth - kPad * 2,
                            fill(Str::Current, current < _choices.size() ? choiceName(_choices[current]) : tr(Str::ChooseOff)), kNormal, Color::Ink);
    }

    void App::drawChooseBottom()
    {
        std::vector<std::string> names;

        for (const FoundPlugin &plugin : _choices)
            names.push_back(choiceName(plugin));
        names.push_back(tr(Str::ChooseOff));
        drawChoices(_choiceList, names, currentChoice());
    }

    void App::startDiagnosis(const std::string &path)
    {
        Busy busy;

        _scanFolders = 0;
        _scanFound = 0;
        busy.title = tr(Str::Diagnose);
        busy.label = Str::SdChecking;
        busy.canCancel = path.empty();
        busy.isScan = path.empty();
        busy.after = [this, isSingle = !path.empty()] { showDiagnosis(isSingle); };
        startJob(std::move(busy), [this, path]
        {
            const std::string   &plugins = _installer.layout().plugins;
            const TitleCheck    hasTitle = _titles.ok ? TitleCheck([this](uint64_t id) { return _titles.ids.count(id) != 0; }) : TitleCheck();
            ScanResult          found;

            _running = platform::detectLuma();
            _troubled.clear();
            _crowded.clear();
            if (!path.empty())
                found.files.push_back({ path, 0 });
            else if (_sd.type(plugins) != EntryType::None)
            {
                ScanOptions options;

                options.root = plugins;
                options.cancelled = [this] { return _transfer.cancel.load(); };
                options.progress = [this](size_t folders, size_t files)
                {
                    _scanFolders = static_cast<uint32_t>(folders);
                    _scanFound = static_cast<uint32_t>(files);
                };
                found = scanPlugins(_sd, options);
            }
            _checkCancelled = found.cancelled;
            _checkIncomplete = found.incomplete;
            _checkedCount = 0;
            for (const FoundPlugin &file : found.files)
            {
                if (_checkCancelled || _transfer.cancel.load())
                {
                    _checkCancelled = true;
                    return;
                }

                std::vector<Trouble> troubles = diagnose(_sd, file.path, plugins, _running, hasTitle);

                _checkedCount++;
                if (path.empty())
                {
                    if (std::find(troubles.begin(), troubles.end(), Trouble::Disabled) != troubles.end())
                        continue;
                    if (std::find(troubles.begin(), troubles.end(), Trouble::SeveralEnabled) != troubles.end())
                    {
                        const std::string folder = file.path.substr(0, file.path.rfind('/'));

                        if (_crowded.empty() || _crowded.back() != folder)
                            _crowded.push_back(folder);
                    }
                    troubles.erase(std::remove_if(troubles.begin(), troubles.end(), [](Trouble trouble)
                    {
                        return trouble == Trouble::GameNotFound || trouble == Trouble::SeveralEnabled;
                    }), troubles.end());
                }
                if (!troubles.empty())
                    _troubled.push_back({ file.path, std::move(troubles) });
            }
        });
    }

    void App::showDiagnosis(bool isSingle)
    {
        std::vector<std::pair<std::string, Color>>  body;
        Str                                         loader = Str::LoaderOff;
        const bool                                  hasLoaderTrouble = findLoaderTrouble(_running, loader);
        const bool                                  isClean = !hasLoaderTrouble && _troubled.empty() && _crowded.empty();

        if (_checkCancelled)
            return;
        if (!isSingle)
            body.push_back({ fill(Str::SdCheckCount, std::to_string(_checkedCount)), Color::Ink });
        if (_checkIncomplete)
            body.push_back({ tr(Str::ScanIncomplete), Color::Warn });
        if (hasLoaderTrouble)
            body.push_back({ (body.empty() ? "" : "\n") + tr(loader), Color::Warn });
        for (const std::string &folder : _crowded)
        {
            const std::string titleId = normalizeTitleId(folder.substr(folder.rfind('/') + 1));

            body.push_back({ (body.empty() ? "" : "\n") + gameName(titleId, titleId), Color::Ink });
            body.push_back({ "- " + tr(Str::TroubleSeveral), Color::Warn });
        }
        for (const TroubledFile &file : _troubled)
        {
            body.push_back({ (body.empty() ? "" : "\n") + shownPath(file.path), Color::Ink });
            for (Trouble trouble : file.troubles)
                body.push_back({ "- " + tr(troubleText(trouble)), Color::Warn });
        }
        if (isClean)
            body.push_back({ (body.empty() ? "" : "\n") + tr(Str::DiagnoseVersion), Color::Ink });
        if (!isSingle && _checkedCount != 0)
            body.push_back({ "\n" + tr(Str::DiagnoseMore), Color::Dim });
        showMessage(tr(isClean ? Str::DiagnoseNone : Str::DiagnoseFound), isClean ? Color::Ok : Color::Warn, body);
    }
}
