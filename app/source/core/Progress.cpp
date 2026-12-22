#include "core/Progress.hpp"

#include <algorithm>
#include <cmath>

namespace core
{
    static constexpr float      kMostRatio = 0.99f;
    static constexpr uint64_t   kSample = 250, kPause = 5000, kWarmUp = 2000, kRefresh = 1000, kSlidePeriod = 2400;
    static constexpr double     kSmoothing = 2500, kSlowest = 1024, kLongest = 99 * 60;

    float ProgressView::ratio() const
    {
        return isKnown() ? std::min(static_cast<float>(done) / static_cast<float>(total), kMostRatio) : 0;
    }

    void Progress::write(Str label, Unit unit, uint32_t total, uint32_t done, uint32_t phase)
    {
        const uint32_t serial = _serial.load(std::memory_order_relaxed);

        _serial.store(serial + 1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        _label.store(static_cast<uint32_t>(label), std::memory_order_relaxed);
        _unit.store(static_cast<uint32_t>(unit), std::memory_order_relaxed);
        _total.store(total, std::memory_order_relaxed);
        _done.store(done, std::memory_order_relaxed);
        _phase.store(phase, std::memory_order_relaxed);
        _serial.store(serial + 2, std::memory_order_release);
    }

    void Progress::begin(Str label, Unit unit, uint32_t total)
    {
        write(label, unit, total, 0, _phase.load(std::memory_order_relaxed) + 1);
    }

    void Progress::setTotal(uint32_t total)
    {
        write(static_cast<Str>(_label.load(std::memory_order_relaxed)), static_cast<Unit>(_unit.load(std::memory_order_relaxed)), total,
              _done.load(std::memory_order_relaxed), _phase.load(std::memory_order_relaxed));
    }

    void Progress::addBytes(uint32_t count)
    {
        const Unit unit = static_cast<Unit>(_unit.load(std::memory_order_relaxed));

        if (unit == Unit::Bytes || unit == Unit::Download)
            _done.store(_done.load(std::memory_order_relaxed) + count, std::memory_order_relaxed);
    }

    void Progress::reach(uint32_t done)
    {
        if (done > _done.load(std::memory_order_relaxed))
            _done.store(done, std::memory_order_relaxed);
    }

    bool Progress::read(ProgressView &out) const
    {
        const uint32_t  serial = _serial.load(std::memory_order_acquire);
        ProgressView    view;

        if (serial % 2 != 0)
            return false;
        view.label = static_cast<Str>(_label.load(std::memory_order_relaxed));
        view.unit = static_cast<Unit>(_unit.load(std::memory_order_relaxed));
        view.total = _total.load(std::memory_order_relaxed);
        view.done = _done.load(std::memory_order_relaxed);
        view.phase = _phase.load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (_serial.load(std::memory_order_relaxed) != serial)
            return false;
        if (view.total != 0)
            view.done = std::min(view.done, view.total);
        out = view;
        return true;
    }

    void RateMeter::update(uint64_t ms, const ProgressView &view)
    {
        if (view.unit != Unit::Download || view.phase != _phase || view.done < _lastDone)
        {
            *this = RateMeter();
            _phase = view.phase;
        }
        if (view.unit != Unit::Download || view.done == 0)
            return;
        if (!_isRunning || ms < _last || ms - _last > kPause)
        {
            *this = RateMeter();
            _phase = view.phase;
            _start = _last = ms;
            _lastDone = view.done;
            _isRunning = true;
            return;
        }

        const uint64_t passed = ms - _last;

        if (passed < kSample)
            return;

        const double now = static_cast<double>(view.done - _lastDone) * 1000 / static_cast<double>(passed);

        _rate = _hasRate ? _rate + (now - _rate) * static_cast<double>(passed) / (static_cast<double>(passed) + kSmoothing) : now;
        _hasRate = true;
        _last = ms;
        _lastDone = view.done;
        if (ms - _start < kWarmUp || (_shown != 0 && ms - _shown < kRefresh))
            return;
        _shown = ms;
        _speed = _rate >= kSlowest ? static_cast<uint32_t>(std::min(_rate, 4e9)) : 0;
        _left = 0;
        if (_speed != 0 && view.total > view.done)
        {
            const double left = std::ceil((view.total - view.done) / _rate);

            _left = left <= kLongest ? static_cast<uint32_t>(left) : 0;
        }
    }

    float slidePosition(uint64_t ms)
    {
        const float turn = static_cast<float>(ms % kSlidePeriod) / static_cast<float>(kSlidePeriod);

        return 0.5f - 0.5f * std::cos(turn * 6.2831853f);
    }

    DropMotion dropMotion(uint64_t ms)
    {
        const float now = static_cast<float>(ms % 1700), fall = std::min(now / 600, 1.0f);

        return { -14 + 23 * fall * fall, std::min({ now / 200, 1.0f, std::max(0.0f, (1400 - now) / 230) }) };
    }
}
