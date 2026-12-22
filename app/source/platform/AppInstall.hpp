#pragma once
#include "core/Progress.hpp"

#include <3ds.h>
#include <string>

namespace platform
{
    enum class TitleStatus { Ok, BadFile, OtherApp, Failed };

    struct TitleResult
    {
        TitleStatus status = TitleStatus::Failed;
        Result      code = 0;
    };

    bool        isHomebrew();
    TitleResult installSelf(const std::string &path, uint32_t size, core::Progress &progress);
    void        reopenAtExit();
}
