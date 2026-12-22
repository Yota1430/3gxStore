#include "core/GameIcon.hpp"

#include <cstring>

namespace core
{
    static constexpr size_t kLargeIcon = 0x24C0, kTile = 8, kPixel = 2;

    bool copyGameIcon(const std::vector<uint8_t> &info, uint8_t *texture)
    {
        constexpr size_t kFromRow = kIconSize * kTile * kPixel, kToRow = kIconTextureSize * kTile * kPixel;

        if (info.size() != kTitleInfoSize || std::memcmp(info.data(), "SMDH", 4) != 0)
            return false;
        std::memset(texture, 0, kIconTextureSize * kIconTextureSize * kPixel);
        texture += (kIconTextureSize - kIconSize) / kTile * kToRow;
        for (size_t row = 0; row < kIconSize / kTile; row++)
            std::memcpy(texture + row * kToRow, info.data() + kLargeIcon + row * kFromRow, kFromRow);
        return true;
    }
}
