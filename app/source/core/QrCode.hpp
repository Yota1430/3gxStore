#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace core
{
    class QrCode
    {
    public:
        static constexpr int kQuiet = 4;

        bool    make(std::string_view text);
        int     size() const { return _size; }
        bool    isDark(int x, int y) const { return x >= 0 && y >= 0 && x < _size && y < _size && _dark[index(x, y)] != 0; }

    private:
        size_t  index(int x, int y) const { return static_cast<size_t>(y * _size + x); }
        void    fix(int x, int y, bool dark);
        void    drawFixed(int version);
        void    drawFormat(int level, int mask);
        void    place(const std::vector<uint8_t> &words);
        void    flip(int mask);
        int     score() const;

        int                     _size = 0;
        std::vector<uint8_t>    _dark, _fixed;
    };
}
