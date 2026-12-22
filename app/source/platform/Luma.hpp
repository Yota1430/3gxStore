#pragma once
#include "core/Firmware.hpp"

namespace platform
{
#ifdef STORE_TEST
    constexpr bool kAllowUnknownBattery = true;
#else
    constexpr bool kAllowUnknownBattery = false;
#endif

    core::RunningLuma   detectLuma();
    bool                requestReboot();
}
