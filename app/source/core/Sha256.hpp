#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace core
{
    class Sha256
    {
    public:
        using Digest = std::array<uint8_t, 32>;

        void    update(const uint8_t *data, size_t count);
        Digest  finish();

    private:
        void    addBlock(const uint8_t *block);

        std::array<uint32_t, 8>     _state = { 0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19 };
        std::array<uint8_t, 64>     _block = {};
        uint64_t                    _total = 0;
    };

    std::string hexText(const Sha256::Digest &digest);
}
