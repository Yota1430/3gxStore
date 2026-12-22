#include "ui/App.hpp"

#include <3ds.h>

namespace ui
{
    using namespace core;

    static constexpr uint64_t kSpaceMargin = 2 * 1024 * 1024;

    void App::checkLuma()
    {
        uint64_t space = 0;
        uint32_t size = 0;

        _sd.size(_firmPaths.boot, size);
        _sd.progress().begin(Str::LumaChecking, Unit::Bytes, size);
        _firm = inspectFirm(_sd, _firmPaths.boot);
        _firmBackup = pickBackup(_sd, _firmPaths.boot);
        _firmSpace = platform::sdFreeSpace(space) && space >= _catalog.luma.size + kSpaceMargin;
    }

    LumaPlan App::lumaPlan() const
    {
        return planLuma(_running, _firm, _catalog.luma, _firmSpace, _status.battery(), platform::kAllowUnknownBattery);
    }

    std::string App::lumaState() const
    {
        if (_needsRestart)
            return tr(Str::RestartNeeded);
        if (_running.isLuma() && _running.fork == ForkState::Unknown)
            return tr(Str::LumaUnknown);
        if (!_running.isFork())
            return tr(Str::LumaNotInstalled);
        return isNewerThanRunning(_catalog.luma, _running) ? tr(Str::UpdateMark) : _running.version();
    }

    void App::openLuma()
    {
        Busy busy;

        busy.title = tr(Str::LumaName);
        busy.label = Str::LumaChecking;
        busy.after = [this] { showLuma(); };
        startJob(std::move(busy), [this] { checkLuma(); });
    }

    void App::showLuma()
    {
        const LumaPlan plan = lumaPlan();

        _needsRestart = plan == LumaPlan::Restart;
        if (plan == LumaPlan::Restart)
        {
            askRestart();
            return;
        }
        if (plan != LumaPlan::Install && plan != LumaPlan::Update)
        {
            refuseLuma(plan);
            return;
        }
        if (_firmBackup.empty())
        {
            showMessage(tr(Str::LumaRefused), Color::Warn, { { tr(Str::LumaNoBackup), Color::Ink }, { tr(Str::LumaUntouched), Color::Ink } });
            return;
        }

        std::vector<std::pair<std::string, Color>> notes = {
            { fill(Str::LumaCurrent, "Luma3DS " + _firm.version), Color::Ink }, { fill(Str::LumaNew, "MyLuma3DS " + _catalog.luma.version), Color::Ink },
            { fill(Str::LumaBackup, shownPath(_firmBackup)), Color::Ink }, { tr(Str::LumaUnofficial), Color::Ink } };

        if (isOlderBase(_catalog.luma, _running, _firm))
            notes.push_back({ tr(Str::LumaOlderBase), Color::Warn });
        notes.push_back({ tr(Str::LumaKeepPower), Color::Warn });
        notes.push_back({ tr(Str::LumaWillRestart), Color::Ink });
        showMessage(tr(Str::LumaName), Color::Ink, notes, tr(plan == LumaPlan::Update ? Str::LumaUpdate : Str::LumaSwitch), [this] { downloadLuma(); },
                    DialogButton::Cancel, tr(Str::NotNow));
    }

    void App::refuseLuma(LumaPlan plan)
    {
        std::string text;

        switch (plan)
        {
            case LumaPlan::Install:
            case LumaPlan::Update:
            case LumaPlan::Restart:
            case LumaPlan::UpToDate:
                showMessage(tr(Str::LumaName), Color::Ink, { { fill(Str::LumaCurrent, _firm.version), Color::Ink }, { tr(Str::LumaUpToDate), Color::Ink } });
                return;
            case LumaPlan::NoLuma:          text = tr(Str::LumaNotRunning); break;
            case LumaPlan::Unknown:         text = tr(Str::LumaNotChecked); break;
            case LumaPlan::NotFromSd:       text = tr(Str::LumaNotFromSd); break;
            case LumaPlan::NoFirm:          text = tr(Str::LumaNoFirm); break;
            case LumaPlan::BadFirm:         text = tr(Str::LumaBadFirm); break;
            case LumaPlan::NotLumaFirm:     text = tr(Str::LumaOtherFirm); break;
            case LumaPlan::NoRelease:       text = tr(Str::LumaNoRelease); break;
            case LumaPlan::NoSpace:         text = fill(Str::NoSpace, sizeText(_catalog.luma.size + static_cast<uint32_t>(kSpaceMargin))); break;
            case LumaPlan::LowBattery:      text = fill(Str::LumaLowBattery, std::to_string(kSafeBattery) + "%"); break;
            case LumaPlan::UnknownBattery:  text = tr(Str::LumaNoBattery); break;
        }
        showMessage(tr(Str::LumaRefused), Color::Warn, { { text, Color::Ink }, { tr(Str::LumaUntouched), Color::Ink } });
    }

    void App::downloadLuma()
    {
        Busy busy;

        busy.title = "MyLuma3DS " + _catalog.luma.version;
        busy.label = Str::Downloading;
        busy.note = tr(Str::DownloadNote);
        busy.canCancel = true;
        busy.after = [this] { replaceLuma(); };
        startJob(std::move(busy), [this]
        {
            const LumaRelease &release = _catalog.luma;

            _firmReady = false;
            _sd.progress().begin(Str::Downloading, Unit::Download, release.size);
            _netResult = platform::HttpClient().getFile(release.url, _firmPaths.temp, release.size, _transfer);
            if (_netResult.status == platform::NetStatus::Ok)
            {
                _sd.progress().begin(Str::Verifying, Unit::Bytes, release.size);
                _firmReady = isRelease(inspectFirm(_sd, _firmPaths.temp), release);
            }
            if (_transfer.cancel)
                _netResult.status = platform::NetStatus::Cancelled;
            if (!_firmReady || _transfer.cancel)
                _sd.remove(_firmPaths.temp);
        });
    }

    void App::replaceLuma()
    {
        const std::pair<std::string, Color> untouched = { tr(Str::LumaUntouched), Color::Ink };

        if (_netResult.status == platform::NetStatus::Cancelled)
        {
            showMessage(tr(Str::CanceledShort), Color::Ink, { untouched });
            return;
        }
        if (_netResult.status == platform::NetStatus::Failed)
        {
            showMessage(tr(Str::LumaRefused), Color::Warn, { { _netResult.message, Color::Ink }, untouched });
            return;
        }
        if (!_firmReady)
        {
            showMessage(tr(Str::LumaRefused), Color::Warn, { { tr(Str::LumaBadFile), Color::Ink }, untouched });
            return;
        }

        const LumaPlan plan = lumaPlan();

        if (plan != LumaPlan::Install && plan != LumaPlan::Update)
        {
            _sd.remove(_firmPaths.temp);
            refuseLuma(plan);
            return;
        }

        Busy busy;

        busy.title = "MyLuma3DS " + _catalog.luma.version;
        busy.label = Str::LumaReplacing;
        busy.note = tr(Str::LumaKeepPower);
        busy.isLocked = true;
        busy.after = [this] { finishLuma(); };
        startJob(std::move(busy), [this]
        {
            _swap = swapFirm(_sd, _firmPaths, _catalog.luma, _firm.sha256);
            if (_swap.status != SwapStatus::RestoreFailed && _sd.type(_firmPaths.temp) == EntryType::File)
                _sd.remove(_firmPaths.temp);
        });
    }

    void App::finishLuma()
    {
        const std::pair<std::string, Color> untouched = { tr(Str::LumaUntouched), Color::Ink };

        switch (_swap.status)
        {
            case SwapStatus::Ok:
                _needsRestart = true;
                _firmBackup = _swap.backup;
                showMessage(tr(Str::LumaDone), Color::Ok, { { "MyLuma3DS " + _catalog.luma.version, Color::Ink }, { fill(Str::LumaBackup, shownPath(_swap.backup)), Color::Ink },
                            { tr(Str::LumaRestartToUse), Color::Ink } }, tr(Str::Restart), [this] { restart(); }, DialogButton::Accept, tr(Str::Later));
                break;
            case SwapStatus::BadNewFile:
                showMessage(tr(Str::LumaRefused), Color::Warn, { { tr(Str::LumaBadFile), Color::Ink }, untouched });
                break;
            case SwapStatus::OriginalChanged:
                showMessage(tr(Str::LumaRefused), Color::Warn, { { tr(Str::LumaChanged), Color::Ink } });
                break;
            case SwapStatus::NoBackupName:
                showMessage(tr(Str::LumaRefused), Color::Warn, { { tr(Str::LumaNoBackup), Color::Ink }, untouched });
                break;
            case SwapStatus::Restored:
                showMessage(tr(Str::LumaRefused), Color::Warn, { { tr(Str::LumaRestored), Color::Ink } });
                break;
            case SwapStatus::RestoreFailed:
                showRestoreFailed();
                break;
        }
    }

    void App::showRestoreFailed()
    {
        showMessage(tr(Str::LumaRefused), Color::Warn, { { tr(Str::LumaRestoreFailed), Color::Warn }, { tr(Str::LumaOnPc), Color::Ink }, { shownPath(_swap.backup), Color::Warn } },
                    tr(Str::TryAgain), [this] { retryRestore(); }, DialogButton::Accept, tr(Str::Close));
    }

    void App::retryRestore()
    {
        Busy busy;

        busy.title = tr(Str::LumaName);
        busy.label = Str::LumaRestoring;
        busy.note = tr(Str::LumaKeepPower);
        busy.isLocked = true;
        busy.after = [this] { finishLuma(); };
        startJob(std::move(busy), [this]
        {
            if (restoreFirm(_sd, _firmPaths, _swap.backup, _firm.sha256))
                _swap.status = SwapStatus::Restored;
        });
    }

    void App::askRestart()
    {
        showMessage(tr(Str::RestartNeeded), Color::Ink, { { "MyLuma3DS " + _firm.version, Color::Ink }, { tr(Str::LumaRestartToUse), Color::Ink } }, tr(Str::Restart),
                    [this] { restart(); }, DialogButton::Accept, tr(Str::Later));
    }

    void App::restart()
    {
        constexpr int   kWaitTurns = 100;
        constexpr s64   kTurn = 100 * 1000 * 1000;
        Busy            busy;

        busy.title = tr(Str::LumaName);
        busy.label = Str::Restarting;
        busy.isLocked = true;
        busy.after = [this] { showMessage(tr(Str::CouldNotRestart), Color::Warn, { { tr(Str::RestartByHand), Color::Ink } }); };
        startJob(std::move(busy), [this]
        {
            if (platform::requestReboot())
                for (int i = 0; i < kWaitTurns && !_transfer.cancel; i++)
                    svcSleepThread(kTurn);
        });
    }
}
