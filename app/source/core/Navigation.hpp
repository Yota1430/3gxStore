#pragma once

namespace core
{
    struct PadState
    {
        bool up = false, down = false, left = false, right = false;
        bool stickUp = false, stickDown = false, stickLeft = false, stickRight = false;
    };

    struct Navigation
    {
        int move = 0;
        int page = 0;
        int scroll = 0;
    };

    constexpr Navigation navigate(const PadState &pad, bool canScroll)
    {
        Navigation  out;
        const int   stick = (pad.stickDown ? 1 : 0) - (pad.stickUp ? 1 : 0);

        out.move = (pad.down ? 1 : 0) - (pad.up ? 1 : 0);
        out.page = (pad.right ? 1 : 0) - (pad.left ? 1 : 0);
        if (canScroll)
            out.scroll = stick;
        else
        {
            out.move = out.move != 0 ? out.move : stick;
            out.page = out.page != 0 ? out.page : (pad.stickRight ? 1 : 0) - (pad.stickLeft ? 1 : 0);
        }
        return out;
    }

    enum class DialogButton { None, Accept, Cancel };

    constexpr DialogButton moveFocus(DialogButton focus, int move)
    {
        return move == 0 ? focus : focus == DialogButton::Accept ? DialogButton::Cancel : DialogButton::Accept;
    }

    constexpr DialogButton pressedButton(bool isQuestion, DialogButton focus, bool a, bool b)
    {
        if (b)
            return DialogButton::Cancel;
        if (!a)
            return DialogButton::None;
        return isQuestion ? focus : DialogButton::Cancel;
    }

    constexpr int stepTab(int tab, int count, bool next) { return (tab + (next ? 1 : count - 1)) % count; }
}
