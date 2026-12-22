#include "core/Sha256.hpp"

#include <algorithm>
#include <cstring>

namespace core
{
    static constexpr uint32_t kRound[64] = {
        0x428A2F98, 0x71374491, 0xB5C0FBCF, 0xE9B5DBA5, 0x3956C25B, 0x59F111F1, 0x923F82A4, 0xAB1C5ED5,
        0xD807AA98, 0x12835B01, 0x243185BE, 0x550C7DC3, 0x72BE5D74, 0x80DEB1FE, 0x9BDC06A7, 0xC19BF174,
        0xE49B69C1, 0xEFBE4786, 0x0FC19DC6, 0x240CA1CC, 0x2DE92C6F, 0x4A7484AA, 0x5CB0A9DC, 0x76F988DA,
        0x983E5152, 0xA831C66D, 0xB00327C8, 0xBF597FC7, 0xC6E00BF3, 0xD5A79147, 0x06CA6351, 0x14292967,
        0x27B70A85, 0x2E1B2138, 0x4D2C6DFC, 0x53380D13, 0x650A7354, 0x766A0ABB, 0x81C2C92E, 0x92722C85,
        0xA2BFE8A1, 0xA81A664B, 0xC24B8B70, 0xC76C51A3, 0xD192E819, 0xD6990624, 0xF40E3585, 0x106AA070,
        0x19A4C116, 0x1E376C08, 0x2748774C, 0x34B0BCB5, 0x391C0CB3, 0x4ED8AA4A, 0x5B9CCA4F, 0x682E6FF3,
        0x748F82EE, 0x78A5636F, 0x84C87814, 0x8CC70208, 0x90BEFFFA, 0xA4506CEB, 0xBEF9A3F7, 0xC67178F2,
    };

    static constexpr uint32_t turn(uint32_t value, int bits) { return (value >> bits) | (value << (32 - bits)); }

    void Sha256::addBlock(const uint8_t *block)
    {
        uint32_t                    words[64];
        std::array<uint32_t, 8>     s = _state;

        for (int i = 0; i < 16; i++)
            words[i] = static_cast<uint32_t>(block[i * 4]) << 24 | static_cast<uint32_t>(block[i * 4 + 1]) << 16
                     | static_cast<uint32_t>(block[i * 4 + 2]) << 8 | block[i * 4 + 3];
        for (int i = 16; i < 64; i++)
        {
            const uint32_t a = words[i - 15], b = words[i - 2];

            words[i] = words[i - 16] + (turn(a, 7) ^ turn(a, 18) ^ (a >> 3)) + words[i - 7] + (turn(b, 17) ^ turn(b, 19) ^ (b >> 10));
        }
        for (int i = 0; i < 64; i++)
        {
            const uint32_t first = s[7] + (turn(s[4], 6) ^ turn(s[4], 11) ^ turn(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + kRound[i] + words[i];
            const uint32_t second = (turn(s[0], 2) ^ turn(s[0], 13) ^ turn(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));

            s = { first + second, s[0], s[1], s[2], s[3] + first, s[4], s[5], s[6] };
        }
        for (size_t i = 0; i < s.size(); i++)
            _state[i] += s[i];
    }

    void Sha256::update(const uint8_t *data, size_t count)
    {
        while (count > 0)
        {
            const size_t used = static_cast<size_t>(_total % 64);
            const size_t part = std::min(count, 64 - used);

            std::memcpy(_block.data() + used, data, part);
            _total += part;
            data += part;
            count -= part;
            if (used + part == 64)
                addBlock(_block.data());
        }
    }

    Sha256::Digest Sha256::finish()
    {
        const uint64_t  bits = _total * 8;
        uint8_t         tail[8];
        const uint8_t   mark = 0x80, zero = 0;
        Digest          digest;

        for (int i = 0; i < 8; i++)
            tail[i] = static_cast<uint8_t>(bits >> (56 - i * 8));
        update(&mark, 1);
        while (_total % 64 != 56)
            update(&zero, 1);
        update(tail, sizeof(tail));
        for (size_t i = 0; i < digest.size(); i++)
            digest[i] = static_cast<uint8_t>(_state[i / 4] >> (24 - i % 4 * 8));
        return digest;
    }

    std::string hexText(const Sha256::Digest &digest)
    {
        std::string text;

        for (uint8_t byte : digest)
        {
            text += "0123456789abcdef"[byte >> 4];
            text += "0123456789abcdef"[byte & 15];
        }
        return text;
    }
}
