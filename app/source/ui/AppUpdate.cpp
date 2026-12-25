#include "ui/App.hpp"
#include "platform/AppInstall.hpp"

#include <cstdio>
#include <set>

namespace ui
{
    using namespace core;

    static constexpr uint64_t kSpaceMargin = 2 * 1024 * 1024;

    bool App::hasAppUpdate() const
    {
        return isNewerApp(_app.version, STORE_VERSION) && _app.package(platform::isHomebrew()).isValid();
    }

    bool App::canUpdateApp() const { return !platform::isHomebrew() || isAppPath(_appPaths.target); }

    std::string App::appState() const
    {
        return _appUpdated ? tr(Str::AppReopen) : hasAppUpdate() ? tr(Str::UpdateMark) : std::string(STORE_VERSION);
    }

    std::vector<std::pair<std::string, Color>> App::appLines() const
    {
        const AppRelease &app = _app;

        if (_appUpdated)
            return { { fill(Str::LumaNew, app.version), Color::Ink }, { tr(Str::AppReopenToUse), Color::Warn } };

        std::vector<std::pair<std::string, Color>> lines = { { fill(Str::LumaCurrent, STORE_VERSION), Color::Ink } };

        if (hasAppUpdate())
            lines.push_back({ fill(Str::LumaNew, app.version) + (isDate(app.date) ? "  " + dateText(app.date) : "") + "  "
                              + sizeText(app.package(platform::isHomebrew()).size), Color::Ok });
        else if (_appKnown)
            lines.push_back({ tr(Str::LumaUpToDate), Color::Dim });
        return lines;
    }

    void App::prepareApp()
    {
        if (_appChecked)
            return;
        recoverApp(_sd, _appPaths, _appPaths.target);
        _appChecked = true;
    }

    void App::checkApp(bool isManual)
    {
        Busy busy;

        busy.title = tr(Str::AppName);
        busy.label = Str::CheckingApp;
        busy.canCancel = true;
        busy.after = [this, isManual] { finishCheck(isManual); };
        startJob(std::move(busy), [this]
        {
            const std::string   download = _installer.layout().temp() + "/app.json";
            std::string         text;

            _newOk = false;
            prepareApp();
            _sd.progress().begin(Str::CheckingApp, Unit::Download);
            _netResult = platform::HttpClient().getUnsized(APP_URL, download, kMaxAppInfoSize, _transfer);
            if (_netResult.status == platform::NetStatus::Ok)
            {
                _newOk = _sd.readText(download, text, kMaxAppInfoSize) && parseApp(text, platform::kAllowLocalHttp, _newApp);
                _netResult.message = tr(Str::LumaBadFile);
            }
            _sd.remove(download);
        });
    }

    void App::finishCheck(bool isManual)
    {
        if (_newOk)
        {
            _app = std::move(_newApp);
            _appKnown = true;
            if (isManual || (hasAppUpdate() && canUpdateApp()))
                openAppUpdate();
        }
        else if (isManual && _netResult.status != platform::NetStatus::Cancelled)
            showMessage(tr(Str::AppCheckFailed), Color::Warn, { { _netResult.message, Color::Ink } });
    }

    void App::openAppUpdate()
    {
        std::vector<std::pair<std::string, Color>> lines = appLines();

        if (_appUpdated)
        {
            showAppDone();
            return;
        }
        if (hasAppUpdate() && canUpdateApp())
        {
            showMessage(tr(Str::AppUpdateLabel), Color::Ink, lines, tr(Str::LumaUpdate), [this] { downloadApp(); }, DialogButton::Cancel, tr(Str::Later));
            return;
        }
        if (hasAppUpdate())
            lines.push_back({ tr(Str::AppNoFile), Color::Warn });
        showMessage(tr(Str::AppUpdateLabel), Color::Ink, lines);
    }

    void App::downloadApp()
    {
        Busy busy;

        busy.title = tr(Str::AppName) + " " + _app.version;
        busy.label = Str::Downloading;
        busy.note = tr(Str::DownloadNote);
        busy.canCancel = true;
        busy.after = [this] { replaceApp(); };
        startJob(std::move(busy), [this]
        {
            const AppPackage    &package = _app.package(platform::isHomebrew());
            std::string         sha256;
            uint64_t            space = 0;
            uint32_t            size = 0;

            _appReady = false;
            _netResult = platform::NetResult();
            _installer.cleanTemp();
            if (!platform::sdFreeSpace(space) || space < package.size * 2ull + kSpaceMargin)
            {
                _netResult.message = fill(Str::NoSpace, sizeText(package.size * 2 + static_cast<uint32_t>(kSpaceMargin)));
                return;
            }
            _sd.progress().begin(Str::Downloading, Unit::Download, package.size);
            _netResult = platform::HttpClient().getFile(package.url, _appPaths.temp, package.size, _transfer);
            if (_netResult.status == platform::NetStatus::Ok)
            {
                _sd.progress().begin(Str::Verifying, Unit::Bytes, package.size);
                _appReady = _sd.hash(_appPaths.temp, sha256, size) && size == package.size && sha256 == package.sha256
                    && (!platform::isHomebrew() || isHomebrewFile(_sd, _appPaths.temp));
            }
            if (_transfer.cancel)
                _netResult.status = platform::NetStatus::Cancelled;
            if (!_appReady || _transfer.cancel)
                _sd.remove(_appPaths.temp);
        });
    }

    void App::replaceApp()
    {
        const std::pair<std::string, Color> untouched = { tr(Str::AppUntouched), Color::Ink };

        if (_netResult.status == platform::NetStatus::Cancelled)
        {
            showMessage(tr(Str::CanceledShort), Color::Ink, { untouched });
            return;
        }
        if (_netResult.status == platform::NetStatus::Failed)
        {
            showMessage(tr(Str::AppRefused), Color::Warn, { { _netResult.message, Color::Ink }, untouched });
            return;
        }
        if (!_appReady)
        {
            showMessage(tr(Str::AppRefused), Color::Warn, { { tr(Str::LumaBadFile), Color::Ink }, untouched });
            return;
        }

        Busy busy;

        busy.title = tr(Str::AppName) + " " + _app.version;
        busy.label = Str::Installing;
        busy.note = tr(Str::LumaKeepPower);
        busy.isLocked = true;
        busy.after = [this] { finishApp(); };
        startJob(std::move(busy), [this]
        {
            const AppPackage &package = _app.package(platform::isHomebrew());

            _appError.clear();
            _appSwap = AppSwapResult();
            if (platform::isHomebrew())
            {
                _appSwap = swapApp(_sd, _appPaths, package);
                _appUpdated = _appSwap.status == AppSwapStatus::Ok;
                if (_appSwap.status == AppSwapStatus::BadNewFile)
                    _appError = tr(Str::LumaBadFile);
                else if (_appSwap.status == AppSwapStatus::BadTarget)
                    _appError = tr(Str::AppNoFile);
                else
                    _appError = tr(Str::SdWrite);
            }
            else
            {
                const platform::TitleResult result = platform::installSelf(_appPaths.temp, package.size, _sd.progress());
                char                        code[16];

                std::snprintf(code, sizeof(code), "%08lX", static_cast<unsigned long>(result.code));
                _appUpdated = result.status == platform::TitleStatus::Ok;
                _appError = result.status == platform::TitleStatus::BadFile ? tr(Str::LumaBadFile)
                    : result.status == platform::TitleStatus::OtherApp ? tr(Str::AppOther) : fill(Str::AppInstallCode, code);
            }
            if (_sd.type(_appPaths.temp) == EntryType::File)
                _sd.remove(_appPaths.temp);
        });
    }

    void App::finishApp()
    {
        if (_appUpdated)
            showAppDone();
        else if (_appSwap.status == AppSwapStatus::RestoreFailed)
            showMessage(tr(Str::AppRefused), Color::Warn, { { tr(Str::AppRestoreFailed), Color::Warn },
                        { shownPath(_appSwap.backup) + "\n-> " + shownPath(_appPaths.target), Color::Ink } });
        else
            showMessage(tr(Str::AppRefused), Color::Warn, { { _appError, Color::Ink }, { tr(Str::AppUntouched), Color::Ink } });
    }

    void App::showAppDone()
    {
        const bool canReopen = !platform::isHomebrew();

        showMessage(tr(Str::AppDone), Color::Ok, { { tr(Str::AppName) + " " + _app.version, Color::Ink }, { tr(Str::AppReopenToUse), Color::Ink } },
                    tr(canReopen ? Str::AppReopen : Str::AppExit), [this, canReopen]
        {
            if (canReopen)
                platform::reopenAtExit();
            _quit = true;
        }, DialogButton::Accept, tr(Str::Later));
    }

    void App::askUpdate(const std::vector<BatchItem> &items, const std::string &title)
    {
        std::vector<std::pair<std::string, Color>>  lines;
        uint32_t                                    total = 0;

        _batch = items;
        for (const BatchItem &item : _batch)
            total += item.downloadSize;
        lines.push_back({ countText(_batch.size(), Str::PluginOne, Str::PluginMany) + "  " + sizeText(total), Color::Ink });
        for (const BatchItem &item : _batch)
        {
            const Plugin *plugin = _catalog.findPlugin(item.id);

            lines.push_back({ batchName(item) + "  " + item.current + " -> " + item.next, Color::Dim });
            if (plugin != nullptr && plugin->isCautious())
                lines.push_back({ tr(Str::CautionBadge) + ": " + plugin->caution.shown(), Color::Warn });
        }
        showMessage(title, Color::Ink, lines, tr(Str::LumaUpdate), [this, title] { runUpdate(title); });
    }

    std::string App::batchName(const BatchItem &item) const { return pluginName(item.id, item.name); }

    void App::runUpdate(const std::string &title)
    {
        Busy busy;

        _batchIndex = 0;
        busy.title = title;
        busy.label = Str::CheckingSd;
        busy.canCancel = true;
        busy.isBatch = true;
        busy.after = [this] { finishUpdateAll(); };
        startJob(std::move(busy), [this]
        {
            BatchTools              tools;
            std::set<std::string>   folders;

            tools.canLoadOld = _running.canLoadOld;
            tools.allowLocalHttp = platform::kAllowLocalHttp;
            tools.started = [this](size_t index) { _batchIndex = static_cast<uint32_t>(index); };
            tools.cancelled = [this] { return _transfer.cancel.load(); };
            tools.hasSpace = [](uint32_t size)
            {
                uint64_t space = 0;

                return platform::sdFreeSpace(space) && space >= size + kSpaceMargin;
            };
            tools.fetch = [this](const InstallPlan &plan) -> FetchResult
            {
                _plan = plan;

                const platform::NetResult result = downloadAll();

                switch (result.status)
                {
                    case platform::NetStatus::Ok:           return { FetchStatus::Ok, "" };
                    case platform::NetStatus::Cancelled:    return { FetchStatus::Cancelled, "" };
                    case platform::NetStatus::Mismatch:     return { FetchStatus::Mismatch, "" };
                    case platform::NetStatus::Failed:       break;
                }
                return { FetchStatus::Failed, result.message };
            };
            _batchResults = updateAll(_sd, _installer, _catalog, _batch, tools);
            for (const BatchItem &item : _batch)
                folders.insert(_installer.layout().folderOf(item.titleId));
            for (const std::string &folder : folders)
                syncScan(folder);
        });
    }

    std::string App::batchReason(const BatchResult &result) const
    {
        switch (result.status)
        {
            case BatchStatus::NotDone:
            case BatchStatus::Updated:          break;
            case BatchStatus::Changed:          return tr(Str::SkipChanged);
            case BatchStatus::Missing:          return tr(Str::FileNotFound);
            case BatchStatus::NeedsLuma:        return tr(Str::SkipLuma);
            case BatchStatus::Unreadable:       return tr(Str::SdRead);
            case BatchStatus::BadPlan:          return tr(Str::BadPath);
            case BatchStatus::NoSpace:          return tr(Str::BatchNoSpace);
            case BatchStatus::DownloadFailed:   return result.message;
            case BatchStatus::BadFile:          return tr(Str::LumaBadFile);
            case BatchStatus::Failed:           return tr(Str::InstallFailed);
            case BatchStatus::RollbackFailed:   return tr(Str::RollbackFailed);
        }
        return std::string();
    }

    void App::finishUpdateAll()
    {
        std::string                                 updated, skipped, failed, left;
        std::vector<std::string>                    kept;
        std::vector<std::pair<std::string, Color>>  lines;

        for (size_t i = 0; i < _batchResults.size(); i++)
        {
            const BatchResult   &result = _batchResults[i];
            const std::string   name = "\n" + batchName(_batch[i]);

            if (result.status == BatchStatus::Updated)
                updated += name + "  " + _batch[i].next;
            else if (result.status == BatchStatus::NotDone)
                left += name;
            else
                (result.isSkipped() ? skipped : failed) += name + ": " + batchReason(result);
            kept.insert(kept.end(), result.kept.begin(), result.kept.end());
        }
        if (!updated.empty())
            lines.push_back({ tr(Str::BatchUpdated) + updated, Color::Ok });
        if (!skipped.empty())
            lines.push_back({ tr(Str::BatchSkipped) + skipped, Color::Warn });
        if (!failed.empty())
            lines.push_back({ tr(Str::BatchFailed) + failed, Color::Warn });
        if (!left.empty())
            lines.push_back({ tr(Str::BatchLeft) + left, Color::Ink });
        if (!kept.empty())
        {
            std::string names;

            for (const std::string &path : kept)
                names += "\n" + path;
            lines.push_back({ tr(Str::KeptExisting) + names, Color::Dim });
        }
        _batch.clear();
        _batchResults.clear();
        closeActions();
        showMessage(tr(Str::BatchDone), Color::Ink, lines);
    }
}
