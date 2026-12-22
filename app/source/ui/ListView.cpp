#include "ui/ListView.hpp"
#include "ui/Canvas.hpp"

#include <algorithm>
#include <cmath>

namespace ui
{
    void ListView::place(float newTop, float newHeight, float newRowHeight)
    {
        view.top = newTop;
        view.height = newHeight;
        rowHeight = newRowHeight;
        view.content = count * rowHeight;
        view.stop();
    }

    void ListView::reset(int newCount)
    {
        count = newCount;
        selected = 0;
        view.content = count * rowHeight;
        view.scroll = 0;
        view.stop();
    }

    void ListView::showSelected()
    {
        const float y = selected * rowHeight;

        view.stop();
        view.scroll = std::max(std::min(view.scroll, y), y + rowHeight - view.height);
        view.clamp();
    }

    void ListView::move(int amount)
    {
        if (count == 0)
            return;
        if (amount == 1 || amount == -1)
            selected = (selected + amount + count) % count;
        else
            selected = std::min(std::max(selected + amount, 0), count - 1);
        showSelected();
    }

    int ListView::touch(const Input &input)
    {
        if ((input.down & ~static_cast<u32>(KEY_TOUCH)) != 0)
            view.stop();
        if (view.update(input.touch, kBottomWidth) && selectionFollows && count > 0)
        {
            const int first = static_cast<int>(std::ceil(view.scroll / rowHeight));
            const int last = static_cast<int>((view.scroll + view.height) / rowHeight) - 1;

            selected = std::min(std::max(std::min(selected, std::max(last, first)), first), count - 1);
        }
        if (!input.tapped || input.touch.y < view.top || input.touch.y >= view.top + view.height || !view.allowsTap(input.touch.x, kBottomWidth))
            return -1;

        const int index = static_cast<int>((input.touch.y - view.top + view.scroll) / rowHeight);

        return index < count ? index : -1;
    }

    bool ListView::row(int index, float &y) const
    {
        y = view.top + index * rowHeight - view.scroll;
        return y + rowHeight > view.top && y < view.top + view.height;
    }
}
