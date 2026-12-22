#pragma once
#include "core/Progress.hpp"
#include "core/Catalog.hpp"
#include "core/QrCode.hpp"
#include "core/Text.hpp"
#include "core/Theme.hpp"

#include <citro2d.h>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>

namespace ui
{
    using core::Color;

    constexpr float kSmall = 0.46f, kNormal = 0.52f, kBig = 0.72f;

    constexpr float kTopWidth = 400, kBottomWidth = 320, kHeight = 240;

    enum class Align { Left, Center, Right };

    class Canvas
    {
    public:
        bool            init();
        void            exit();
        bool            hasJapaneseFont() const { return _japanese; }

        void            setTheme(const core::Theme &theme) { _theme = &theme; }

        void            begin();
        void            select(gfxScreen_t screen);
        void            end();

        void            rect(float x, float y, float w, float h, Color color);
        void            roundRect(float x, float y, float w, float h, float r, Color color);
        void            triangle(float x0, float y0, float x1, float y1, float x2, float y2, Color color);
        void            dropMark(float x, float y, float scale, const core::DropMotion &motion);
        void            text(float x, float y, float height, const std::string &text, float scale, Color color, Align align = Align::Left);
        void            textFit(float x, float y, float height, float width, const std::string &text, float scale, Color color);
        void            icon(float x, float y, float size, const core::Icon &icon);
        bool            gameIcon(float x, float y, float size, u64 id, FS_MediaType media);
        void            forgetMissingIcons();
        void            qr(float x, float y, float scale, const core::QrCode &code);

        float           width(std::string_view text, float scale);
        core::CharWidth measure(float scale);

    private:
        void            fillRound(float x, float y, float w, float h, float r, u32 color);
        void            drawText(float x, float y, float height, const std::string &text, float scale, u32 color, Align align);
        u32             resolve(Color color) const;
        float           charWidth(char32_t c);
        float           rawWidth(const std::string &text);

        C3D_RenderTarget                    *_top = nullptr;
        C3D_RenderTarget                    *_bottom = nullptr;
        C2D_Font                            _font = nullptr;
        C2D_TextBuf                         _drawBuffer = nullptr;
        C2D_TextBuf                         _measureBuffer = nullptr;
        std::unordered_map<char32_t, float> _widths;
        std::map<u64, C3D_Tex>              _icons;
        std::set<u64>                       _missingIcons;
        const core::Theme                   *_theme = &core::kThemes[0];
        bool                                _japanese = false;
    };
}
