#pragma once
#include "core/Strings.hpp"

#include <cstdint>
#include <string>

namespace core
{
    std::string clockText(int month, int day, int weekday, int hour, int minute, Language language);

    struct Battery
    {
        int     percent = -1;
        int     fill = -1;
        bool    charging = false;

        bool        isKnown() const { return fill >= 0; }
        bool        isLow() const { return isKnown() && fill <= 15 && !charging; }
        std::string text() const { return percent >= 0 ? std::to_string(percent) + "%" : std::string(); }
    };

    Battery makeBattery(int percent, int level, bool charging);
}
