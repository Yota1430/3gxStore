#pragma once
#include "core/Status.hpp"

#include <3ds.h>
#include <atomic>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace platform
{
    struct TitleScan
    {
        bool                        ok = false;
        std::map<u64, FS_MediaType> ids;
    };

    TitleScan   scanTitles();
    bool        readTitleInfo(u64 id, FS_MediaType media, std::vector<u8> &out);

    class Worker
    {
    public:
        ~Worker() { wait(); }

        bool    start(std::function<void()> job);
        bool    finished() const { return _done; }
        void    wait();

    private:
        static void entry(void *self);

        std::function<void()>   _job;
        std::atomic<bool>       _done { false };
        Thread                  _thread = nullptr;
    };

    class SystemStatus
    {
    public:
        void            init();
        void            exit();
        bool            poll();
        void            refresh() { _read = false; }

        const std::string   &clock() const { return _clock; }
        const core::Battery &battery() const { return _battery; }

    private:
        bool            _mcu = false, _ptm = false, _read = false;
        u64             _last = 0;
        std::string     _clock;
        core::Battery   _battery;
    };

    core::Language  systemLanguage();
    std::string     consoleToken();
    bool            inputText(const std::string &hint, const std::string &accept, int maxLength, std::string &text);
}
