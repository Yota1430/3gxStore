#include "platform/System.hpp"
#include "core/GameIcon.hpp"

#include <cstdio>
#include <ctime>

namespace platform
{
    static bool readTitles(FS_MediaType media, std::map<u64, FS_MediaType> &out)
    {
        u32 count = 0, read = 0;

        if (R_FAILED(AM_GetTitleCount(media, &count)))
            return false;
        if (count == 0)
            return true;
        if (count > 16384)
            return false;

        std::vector<u64> ids(count);

        if (R_FAILED(AM_GetTitleList(&read, media, count, ids.data())))
            return false;
        for (u32 i = 0; i < read && i < count; i++)
            out.emplace(ids[i], media);
        return true;
    }

    TitleScan scanTitles()
    {
        TitleScan   scan;
        bool        inserted = false;

        if (R_FAILED(amInit()))
            return scan;
        scan.ok = readTitles(MEDIATYPE_SD, scan.ids);
        if (scan.ok && R_SUCCEEDED(FSUSER_CardSlotIsInserted(&inserted)) && inserted)
            readTitles(MEDIATYPE_GAME_CARD, scan.ids);
        amExit();
        return scan;
    }

    bool readTitleInfo(u64 id, FS_MediaType media, std::vector<u8> &out)
    {
        const u32   title[] = { static_cast<u32>(id), static_cast<u32>(id >> 32), static_cast<u32>(media), 0 };
        const u32   icon[] = { 0, 0, 2, 0x6E6F6369, 0 };
        Handle      file = 0;
        u32         read = 0;

        if (R_FAILED(FSUSER_OpenFileDirectly(&file, ARCHIVE_SAVEDATA_AND_CONTENT, { PATH_BINARY, sizeof(title), title },
                                             { PATH_BINARY, sizeof(icon), icon }, FS_OPEN_READ, 0)))
            return false;
        out.resize(core::kTitleInfoSize);

        const Result result = FSFILE_Read(file, &read, 0, out.data(), out.size());

        FSFILE_Close(file);
        return R_SUCCEEDED(result) && read == out.size();
    }

    void Worker::entry(void *self)
    {
        Worker &worker = *static_cast<Worker *>(self);

        worker._job();
        worker._done = true;
    }

    bool Worker::start(std::function<void()> job)
    {
        s32 priority = 0x30;

        wait();
        _job = std::move(job);
        _done = false;
        svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
        _thread = threadCreate(entry, this, 128 * 1024, priority + 1, -2, false);
        return _thread != nullptr;
    }

    void Worker::wait()
    {
        if (_thread == nullptr)
            return;
        threadJoin(_thread, U64_MAX);
        threadFree(_thread);
        _thread = nullptr;
        _job = nullptr;
    }

    void SystemStatus::init()
    {
        _mcu = R_SUCCEEDED(mcuHwcInit());
        _ptm = R_SUCCEEDED(ptmuInit());
    }

    void SystemStatus::exit()
    {
        if (_mcu)
            mcuHwcExit();
        if (_ptm)
            ptmuExit();
        _mcu = _ptm = false;
    }

    bool SystemStatus::poll()
    {
        const u64 now = svcGetSystemTick();

        if (_read && now - _last < SYSCLOCK_ARM11)
            return false;
        _read = true;
        _last = now;

        const time_t    seconds = time(nullptr);
        struct tm       local = {};
        u8              percent = 0, level = 0, charging = 0;
        std::string     clock;

        if (gmtime_r(&seconds, &local) != nullptr)
            clock = core::clockText(local.tm_mon + 1, local.tm_mday, local.tm_wday, local.tm_hour, local.tm_min, core::language());

        const bool          hasPercent = _mcu && R_SUCCEEDED(MCUHWC_GetBatteryLevel(&percent));
        const bool          hasLevel = _ptm && R_SUCCEEDED(PTMU_GetBatteryLevel(&level));
        const bool          isCharging = _ptm && R_SUCCEEDED(PTMU_GetBatteryChargeState(&charging)) && charging != 0;
        const core::Battery battery = core::makeBattery(hasPercent ? percent : -1, hasLevel ? level : -1, isCharging);
        const bool          changed = clock != _clock || battery.percent != _battery.percent || battery.fill != _battery.fill
                                    || battery.charging != _battery.charging;

        _clock = clock;
        _battery = battery;
        return changed;
    }

    core::Language systemLanguage()
    {
        u8 language = 0;

        return R_SUCCEEDED(CFGU_GetSystemLanguage(&language)) && language == CFG_LANGUAGE_JP ? core::Language::Japanese : core::Language::English;
    }

    std::string consoleToken()
    {
        char    text[40];
        u64     first = 0, second = 0;

        if (R_FAILED(CFGU_GenHashConsoleUnique(0x3A501, &first)) || R_FAILED(CFGU_GenHashConsoleUnique(0x3A502, &second)) || (first | second) == 0)
            return std::string();
        std::snprintf(text, sizeof(text), "%016llx%016llx", static_cast<unsigned long long>(first), static_cast<unsigned long long>(second));
        return text;
    }

    bool inputText(const std::string &hint, const std::string &accept, int maxLength, std::string &text)
    {
        static SwkbdState   keyboard;
        std::vector<char>   buffer(static_cast<size_t>(maxLength) * 3 + 1);

        swkbdInit(&keyboard, SWKBD_TYPE_NORMAL, 2, maxLength);
        swkbdSetHintText(&keyboard, hint.c_str());
        swkbdSetInitialText(&keyboard, text.c_str());
        swkbdSetButton(&keyboard, SWKBD_BUTTON_LEFT, core::tr(core::Str::Cancel).c_str(), false);
        swkbdSetButton(&keyboard, SWKBD_BUTTON_RIGHT, accept.c_str(), true);
        if (swkbdInputText(&keyboard, buffer.data(), buffer.size()) != SWKBD_BUTTON_RIGHT)
            return false;
        text = buffer.data();
        return true;
    }
}
