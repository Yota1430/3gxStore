#pragma once
#include "core/Strings.hpp"

#include <atomic>
#include <cstdint>

namespace core
{
    enum class Unit : uint32_t { None, Bytes, Download, Files };

    struct ProgressView
    {
        Str         label = Str::AppName;
        Unit        unit = Unit::None;
        uint32_t    done = 0, total = 0, phase = 0;

        bool        isKnown() const { return unit != Unit::None && total != 0; }
        float       ratio() const;
        int         percent() const { return static_cast<int>(ratio() * 100); }
    };

    class Progress
    {
    public:
        void    begin(Str label, Unit unit, uint32_t total = 0);
        void    setTotal(uint32_t total);
        void    addBytes(uint32_t count);
        void    reach(uint32_t done);
        bool    read(ProgressView &out) const;

    private:
        void    write(Str label, Unit unit, uint32_t total, uint32_t done, uint32_t phase);

        std::atomic<uint32_t>   _serial { 0 }, _label { 0 }, _unit { 0 }, _total { 0 }, _done { 0 }, _phase { 0 };
    };

    class RateMeter
    {
    public:
        void        update(uint64_t ms, const ProgressView &view);
        uint32_t    speed() const { return _speed; }
        uint32_t    secondsLeft() const { return _left; }

    private:
        uint64_t    _start = 0, _last = 0, _shown = 0;
        uint32_t    _phase = 0, _lastDone = 0, _speed = 0, _left = 0;
        double      _rate = 0;
        bool        _isRunning = false, _hasRate = false;
    };

    float   slidePosition(uint64_t ms);

    struct DropMotion
    {
        float offset = 0, alpha = 0;
    };

    DropMotion  dropMotion(uint64_t ms);
}
