#include "core/Status.hpp"

#include <cstdio>

namespace core
{
    std::string clockText(int month, int day, int weekday, int hour, int minute, Language language)
    {
        char buffer[40];

        if (month < 1 || month > 12 || day < 1 || day > 31 || weekday < 0 || weekday > 6 || hour < 0 || hour > 23 || minute < 0 || minute > 59)
            return std::string();

        const std::string dayName = tr(static_cast<Str>(static_cast<int>(Str::Sunday) + weekday), language);
        const std::string monthName = tr(static_cast<Str>(static_cast<int>(Str::January) + month - 1), language);

        if (language == Language::Japanese)
            std::snprintf(buffer, sizeof(buffer), "%s/%d(%s) %d:%02d", monthName.c_str(), day, dayName.c_str(), hour, minute);
        else
            std::snprintf(buffer, sizeof(buffer), "%s, %s %d %2d:%02d", dayName.c_str(), monthName.c_str(), day, hour, minute);
        return buffer;
    }

    Battery makeBattery(int percent, int level, bool charging)
    {
        Battery battery;

        battery.charging = charging;
        if (percent >= 0 && percent <= 100)
            battery.percent = battery.fill = percent;
        else if (level >= 0 && level <= 5)
            battery.fill = level * 20;
        return battery;
    }
}
