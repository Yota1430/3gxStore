#pragma once
#include <algorithm>

namespace core
{
    struct TouchMotion
    {
        bool    touching = false;
        bool    began = false;
        bool    dragging = false;
        float   x = 0, y = 0;
        float   startX = 0, startY = 0;
        float   dragY = 0;
    };

    struct Scroller
    {
        static constexpr float kBarZone = 20, kMinThumb = 28;
        static constexpr float kFriction = 0.965f, kMaxSpeed = 60, kStartSpeed = 1.5f, kStopSpeed = 0.4f;

        float   top = 0, height = 0, content = 0;
        float   scroll = 0;

        float   maxScroll() const { return std::max(0.0f, content - height); }
        float   thumbHeight() const { return content > height ? std::min(height, std::max(kMinThumb, height * height / content)) : height; }
        float   thumbTop() const { return top + (maxScroll() > 0 ? (height - thumbHeight()) * scroll / maxScroll() : 0); }
        bool    isBarHeld() const { return _held == Held::Bar; }
        bool    isSliding() const { return _held == Held::None && _speed != 0; }

        void    stop() { _speed = 0; }
        void    clamp() { scroll = std::min(std::max(scroll, 0.0f), maxScroll()); }

        bool    update(const TouchMotion &touch, float right)
        {
            const float before = scroll;

            if (touch.began)
            {
                const bool inside = touch.startY >= top && touch.startY < top + height;

                _caught = inside && _speed != 0;
                _speed = 0;
                _held = !inside ? Held::Outside : maxScroll() > 0 && touch.startX >= right - kBarZone ? Held::Bar : Held::List;
                if (_held == Held::Bar)
                {
                    const float grab = touch.startY - thumbTop();

                    _grab = grab >= 0 && grab < thumbHeight() ? grab : thumbHeight() / 2;
                }
            }
            if (touch.touching)
            {
                if (_held == Held::Bar && height > thumbHeight())
                    scroll = (touch.y - _grab - top) / (height - thumbHeight()) * maxScroll();
                else if (_held == Held::List && touch.dragging)
                {
                    scroll -= touch.dragY;
                    _speed = std::min(std::max(_speed * 0.5f - touch.dragY * 0.5f, -kMaxSpeed), kMaxSpeed);
                }
            }
            else
            {
                if (_held == Held::List && std::max(_speed, -_speed) < kStartSpeed)
                    _speed = 0;
                _held = Held::None;
                scroll += _speed;
                _speed *= kFriction;
                if (std::max(_speed, -_speed) < kStopSpeed)
                    _speed = 0;
            }
            clamp();
            if (!touch.touching && (scroll <= 0 || scroll >= maxScroll()))
                _speed = 0;
            return scroll != before;
        }

        bool    allowsTap(float x, float right) const { return !_caught && !(maxScroll() > 0 && x >= right - kBarZone); }

    private:
        enum class Held { None, Outside, List, Bar };

        Held    _held = Held::None;
        float   _speed = 0, _grab = 0;
        bool    _caught = false;
    };
}
