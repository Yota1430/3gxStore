#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace core
{
    template <size_t N>
    class HiddenText
    {
    public:
        constexpr explicit HiddenText(const char (&text)[N])
        {
            for (size_t i = 0; i < N; i++)
                _data[i] = static_cast<uint8_t>(static_cast<uint8_t>(text[i]) ^ mask(i));
        }

        std::string show() const
        {
            const volatile uint8_t  *data = _data.data();
            std::string             text;

            for (size_t i = 0; i + 1 < N; i++)
                text += static_cast<char>(data[i] ^ mask(i));
            return text;
        }

        const std::array<uint8_t, N> &data() const { return _data; }

    private:
        static constexpr uint8_t mask(size_t i) { return static_cast<uint8_t>((i * 73 + 0x9D) ^ (i >> 2) ^ 0x80); }

        std::array<uint8_t, N> _data = {};
    };
}
