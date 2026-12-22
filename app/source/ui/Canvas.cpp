#include "ui/Canvas.hpp"
#include "core/GameIcon.hpp"
#include "platform/System.hpp"

namespace ui
{
    static constexpr float kFontHeight = 30;

    static u32 toColor(u32 rgb)
    {
        return C2D_Color32(rgb >> 16 & 0xFF, rgb >> 8 & 0xFF, rgb & 0xFF, 0xFF);
    }

    u32 Canvas::resolve(Color color) const { return toColor(_theme->get(color)); }

    bool Canvas::init()
    {
        if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE) || !C2D_Init(C2D_DEFAULT_MAX_OBJECTS))
            return false;
        C2D_Prepare();
        _top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
        _bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
        _drawBuffer = C2D_TextBufNew(4096);
        _measureBuffer = C2D_TextBufNew(256);

        u8 region = 0xFF;

        _font = C2D_FontLoadSystem(CFG_REGION_JPN);
        _japanese = _font != nullptr || (R_SUCCEEDED(CFGU_SecureInfoGetRegion(&region)) && region == CFG_REGION_JPN);
        return _top != nullptr && _bottom != nullptr && _drawBuffer != nullptr && _measureBuffer != nullptr;
    }

    void Canvas::exit()
    {
        if (_font != nullptr)
            C2D_FontFree(_font);
        if (_drawBuffer != nullptr)
            C2D_TextBufDelete(_drawBuffer);
        if (_measureBuffer != nullptr)
            C2D_TextBufDelete(_measureBuffer);
        for (auto &item : _icons)
            C3D_TexDelete(&item.second);
        _icons.clear();
        C2D_Fini();
        C3D_Fini();
    }

    void Canvas::begin()
    {
        C2D_TextBufClear(_drawBuffer);
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    }

    void Canvas::select(gfxScreen_t screen)
    {
        C3D_RenderTarget *target = screen == GFX_TOP ? _top : _bottom;

        C2D_TargetClear(target, resolve(Color::Back));
        C2D_SceneBegin(target);
    }

    void Canvas::end()
    {
        C3D_FrameEnd(0);
    }

    void Canvas::rect(float x, float y, float w, float h, Color color)
    {
        C2D_DrawRectSolid(x, y, 0.5f, w, h, resolve(color));
    }

    void Canvas::triangle(float x0, float y0, float x1, float y1, float x2, float y2, Color color)
    {
        const u32 c = resolve(color);

        C2D_DrawTriangle(x0, y0, c, x1, y1, c, x2, y2, c, 0.5f);
    }

    void Canvas::dropMark(float x, float y, float scale, const core::DropMotion &motion)
    {
        const u32   arrow = (resolve(Color::Accent) & 0xFFFFFF) | static_cast<u32>(motion.alpha * 255) << 24, tray = resolve(Color::Ink);
        const auto  box = [&](float left, float top, float w, float h, u32 color)
        {
            C2D_DrawRectSolid(x + left * scale, y + top * scale, 0.5f, w * scale, h * scale, color);
        };

        box(19, 14 + motion.offset, 10, 22, arrow);
        C2D_DrawTriangle(x + 8 * scale, y + (36 + motion.offset) * scale, arrow, x + 40 * scale, y + (36 + motion.offset) * scale, arrow,
                         x + 24 * scale, y + (54 + motion.offset) * scale, arrow, 0.5f);
        box(-3, 50, 6, 21, tray);
        box(45, 50, 6, 21, tray);
        box(3, 65, 42, 6, tray);
    }

    void Canvas::roundRect(float x, float y, float w, float h, float r, Color color)
    {
        fillRound(x, y, w, h, r, resolve(color));
    }

    void Canvas::fillRound(float x, float y, float w, float h, float r, u32 c)
    {
        C2D_DrawRectSolid(x + r, y, 0.5f, w - r * 2, h, c);
        C2D_DrawRectSolid(x, y + r, 0.5f, r, h - r * 2, c);
        C2D_DrawRectSolid(x + w - r, y + r, 0.5f, r, h - r * 2, c);
        C2D_DrawCircleSolid(x + r, y + r, 0.5f, r, c);
        C2D_DrawCircleSolid(x + w - r, y + r, 0.5f, r, c);
        C2D_DrawCircleSolid(x + r, y + h - r, 0.5f, r, c);
        C2D_DrawCircleSolid(x + w - r, y + h - r, 0.5f, r, c);
    }

    void Canvas::text(float x, float y, float height, const std::string &text, float scale, Color color, Align align)
    {
        drawText(x, y, height, text, scale, resolve(color), align);
    }

    void Canvas::drawText(float x, float y, float height, const std::string &text, float scale, u32 color, Align align)
    {
        C2D_Text object;

        if (text.empty())
            return;
        if (align != Align::Left)
            x -= width(text, scale) * (align == Align::Center ? 0.5f : 1.0f);
        C2D_TextFontParse(&object, _font, _drawBuffer, text.c_str());
        C2D_TextOptimize(&object);
        C2D_DrawText(&object, C2D_WithColor, static_cast<int>(x + 0.5f), static_cast<int>(y + (height - kFontHeight * scale) / 2 + 0.5f),
                     0.5f, scale, scale, color);
    }

    void Canvas::textFit(float x, float y, float height, float width, const std::string &text, float scale, Color color)
    {
        this->text(x, y, height, core::ellipsize(text, width, measure(scale)), scale, color);
    }

    void Canvas::icon(float x, float y, float size, const core::Icon &icon)
    {
        fillRound(x, y, size, size, 4, toColor(icon.color));
        drawText(x + size / 2, y, size, icon.text, size / 46, toColor(0xFFFFFF), Align::Center);
    }

    void Canvas::forgetMissingIcons() { _missingIcons.clear(); }

    bool Canvas::gameIcon(float x, float y, float size, u64 id, FS_MediaType media)
    {
        constexpr float                     kUsed = static_cast<float>(core::kIconSize) / core::kIconTextureSize;
        static const Tex3DS_SubTexture      kArea = { core::kIconSize, core::kIconSize, 0, kUsed, kUsed, 0 };
        auto                                it = _icons.find(id);

        if (it == _icons.end())
        {
            std::vector<u8> info;
            C3D_Tex         texture;

            if (_missingIcons.count(id) != 0)
                return false;
            if (!platform::readTitleInfo(id, media, info) || !C3D_TexInit(&texture, core::kIconTextureSize, core::kIconTextureSize, GPU_RGB565))
            {
                _missingIcons.insert(id);
                return false;
            }
            if (!core::copyGameIcon(info, static_cast<u8 *>(texture.data)))
            {
                C3D_TexDelete(&texture);
                _missingIcons.insert(id);
                return false;
            }
            C3D_TexSetFilter(&texture, GPU_LINEAR, GPU_LINEAR);
            C3D_TexFlush(&texture);
            it = _icons.emplace(id, texture).first;
        }

        const float scale = size / core::kIconSize;

        C2D_DrawImageAt({ &it->second, &kArea }, x, y, 0.5f, nullptr, scale, scale);
        return true;
    }

    void Canvas::qr(float x, float y, float scale, const core::QrCode &code)
    {
        const u32   white = toColor(0xFFFFFF), black = toColor(0x000000);
        const float quiet = core::QrCode::kQuiet * scale, size = static_cast<float>(code.size()) * scale;

        C2D_DrawRectSolid(x, y, 0.5f, size + quiet * 2, size + quiet * 2, white);
        for (int row = 0; row < code.size(); row++)
            for (int start = 0; start < code.size();)
            {
                int end = start;

                while (code.isDark(end, row))
                    end++;
                if (end > start)
                    C2D_DrawRectSolid(x + quiet + static_cast<float>(start) * scale, y + quiet + static_cast<float>(row) * scale, 0.5f,
                                      static_cast<float>(end - start) * scale, scale, black);
                start = end + 1;
            }
    }

    float Canvas::rawWidth(const std::string &text)
    {
        C2D_Text    object;
        float       w = 0, h = 0;

        C2D_TextBufClear(_measureBuffer);
        C2D_TextFontParse(&object, _font, _measureBuffer, text.c_str());
        C2D_TextGetDimensions(&object, 1, 1, &w, &h);
        return w;
    }

    float Canvas::charWidth(char32_t c)
    {
        const auto it = _widths.find(c);

        if (it != _widths.end())
            return it->second;

        std::string text = "||";
        std::string encoded;

        core::appendUtf8(encoded, c);
        const float base = rawWidth(text);
        text.insert(1, encoded);

        const float w = rawWidth(text) - base;

        _widths.emplace(c, w);
        return w;
    }

    float Canvas::width(std::string_view text, float scale)
    {
        float       total = 0;
        char32_t    c;

        for (size_t pos = 0; pos < text.size();)
            if (core::decodeUtf8(text, pos, c))
                total += charWidth(c);
        return total * scale;
    }

    core::CharWidth Canvas::measure(float scale)
    {
        return [this, scale](char32_t c) { return charWidth(c) * scale; };
    }
}
