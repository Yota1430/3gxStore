#pragma once
#include "core/Scroller.hpp"

#include <3ds.h>

namespace ui
{
    struct Input
    {
        u32     down = 0;
        u32     repeat = 0;
        bool    tapped = false;

        core::TouchMotion   touch;

        bool    pressed(u32 keys) const { return (down & keys) != 0; }
        bool    tappedIn(float left, float top, float w, float h) const
        {
            return tapped && touch.x >= left && touch.x < left + w && touch.y >= top && touch.y < top + h;
        }
    };

    struct ListView
    {
        core::Scroller  view;
        float           rowHeight = 31;
        int             count = 0, selected = 0;
        bool            selectionFollows = true;

        void    place(float newTop, float newHeight, float newRowHeight);
        void    reset(int newCount);
        void    move(int amount);
        int     touch(const Input &input);
        bool    row(int index, float &y) const;
        void    showSelected();
    };
}
