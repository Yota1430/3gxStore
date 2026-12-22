#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace core
{
    constexpr size_t kTitleInfoSize = 0x36C0;
    constexpr size_t kIconSize = 48, kIconTextureSize = 64;

    bool copyGameIcon(const std::vector<uint8_t> &info, uint8_t *texture);
}
