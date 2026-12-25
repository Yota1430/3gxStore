#pragma once
#include "core/Strings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace core
{
    enum class Color : uint8_t
    {
        Ink,
        Dim,
        Back,
        Panel,
        Line,
        Accent,
        OnAccent,
        OnAccentDim,
        Ok,
        OnAccentOk,
        Warn,
        Input,
        Badge,
        OnBadge,
        Caution,
        CautionBadge,
        OnCautionBadge,
        Count,
    };

    struct Theme
    {
        const char                                              *id;
        Str                                                     name;
        std::array<uint32_t, static_cast<size_t>(Color::Count)> colors;

        uint32_t get(Color color) const { return colors[static_cast<size_t>(color)]; }
    };

    constexpr size_t kThemeCount = 4;

    extern const std::array<Theme, kThemeCount> kThemes;

    struct TextPair
    {
        Color text, back;
    };
    constexpr TextPair kTextPairs[] = {
        { Color::Ink, Color::Back }, { Color::Dim, Color::Back }, { Color::Warn, Color::Back }, { Color::Ok, Color::Back },
        { Color::Ink, Color::Panel }, { Color::Dim, Color::Panel }, { Color::Warn, Color::Panel }, { Color::Ok, Color::Panel },
        { Color::Ink, Color::Input },
        { Color::OnAccent, Color::Accent }, { Color::OnAccentDim, Color::Accent }, { Color::OnAccentOk, Color::Accent },
        { Color::OnBadge, Color::Badge },
        { Color::OnCautionBadge, Color::CautionBadge },
    };
}
