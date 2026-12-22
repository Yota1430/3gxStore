#include "core/QrCode.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <utility>

namespace core
{
    namespace
    {
        constexpr int kMedium = 0, kLow = 1;

        struct Shape
        {
            int version, level, words, check, blocks;

            int dataWords() const { return words - check * blocks; }
            int lengthBits() const { return version < 10 ? 8 : 16; }
            int room() const { return dataWords() - (4 + lengthBits() + 7) / 8; }
        };

        constexpr Shape kShapes[] = {
            { 1, kMedium, 26, 10, 1 }, { 2, kMedium, 44, 16, 1 }, { 3, kMedium, 70, 26, 1 }, { 4, kMedium, 100, 18, 2 }, { 5, kMedium, 134, 24, 2 },
            { 6, kMedium, 172, 16, 4 }, { 7, kMedium, 196, 18, 4 }, { 8, kMedium, 242, 22, 4 }, { 9, kMedium, 292, 22, 5 }, { 10, kMedium, 346, 26, 5 },
            { 10, kLow, 346, 18, 4 },
        };

        struct Field
        {
            std::array<uint8_t, 255>    power = {};
            std::array<uint8_t, 256>    log = {};

            constexpr Field()
            {
                unsigned int value = 1;

                for (size_t i = 0; i < 255; i++)
                {
                    power[i] = static_cast<uint8_t>(value);
                    log[value] = static_cast<uint8_t>(i);
                    value <<= 1;
                    if (value > 255)
                        value ^= 0x11D;
                }
            }
            uint8_t times(uint8_t a, uint8_t b) const { return a == 0 || b == 0 ? 0 : power[(log[a] + log[b]) % 255u]; }
        };

        constexpr Field kField;

        std::vector<uint8_t> makeCheck(const uint8_t *data, size_t count, size_t check)
        {
            std::vector<uint8_t> divisor = { 1 }, rest(data, data + count);

            for (size_t i = 0; i < check; i++)
            {
                divisor.push_back(0);
                for (size_t j = divisor.size() - 1; j > 0; j--)
                    divisor[j] = static_cast<uint8_t>(divisor[j] ^ kField.times(divisor[j - 1], kField.power[i]));
            }
            rest.resize(count + check);
            for (size_t i = 0; i < count; i++)
                for (size_t j = divisor.size() - 1; j > 0; j--)
                    rest[i + j] = static_cast<uint8_t>(rest[i + j] ^ kField.times(divisor[j], rest[i]));
            return std::vector<uint8_t>(rest.begin() + static_cast<std::ptrdiff_t>(count), rest.end());
        }

        class BitWriter
        {
        public:
            void put(unsigned int value, int bits)
            {
                while (bits-- > 0)
                {
                    if (_used % 8 == 0)
                        words.push_back(0);
                    if ((value >> bits & 1) != 0)
                        words.back() = static_cast<uint8_t>(words.back() | 0x80 >> _used % 8);
                    _used++;
                }
            }

            std::vector<uint8_t> words;

        private:
            size_t _used = 0;
        };

        std::vector<uint8_t> makeWords(std::string_view text, const Shape &shape)
        {
            const size_t                        blocks = static_cast<size_t>(shape.blocks), check = static_cast<size_t>(shape.check);
            const size_t                        total = static_cast<size_t>(shape.dataWords()), small = total / blocks, large = total % blocks;
            std::vector<std::vector<uint8_t>>   data, checks;
            std::vector<uint8_t>                out;
            BitWriter                           writer;

            writer.put(4, 4);
            writer.put(static_cast<unsigned int>(text.size()), shape.lengthBits());
            for (char c : text)
                writer.put(static_cast<uint8_t>(c), 8);
            writer.put(0, 4);
            for (uint8_t filler = 0xEC; writer.words.size() < total; filler ^= 0xEC ^ 0x11)
                writer.words.push_back(filler);

            const uint8_t *next = writer.words.data();

            for (size_t i = 0; i < blocks; i++)
            {
                const size_t count = small + (i >= blocks - large ? 1 : 0);

                data.emplace_back(next, next + count);
                checks.push_back(makeCheck(next, count, check));
                next += count;
            }
            for (size_t i = 0; i <= small; i++)
                for (const std::vector<uint8_t> &block : data)
                    if (i < block.size())
                        out.push_back(block[i]);
            for (size_t i = 0; i < check; i++)
                for (const std::vector<uint8_t> &block : checks)
                    out.push_back(block[i]);
            return out;
        }

        int remainder(int value, int bits, int divisor)
        {
            int top = 0, rest = value << bits;

            while (divisor >> (top + 1) != 0)
                top++;
            for (int i = 20; i >= top; i--)
                if ((rest >> i & 1) != 0)
                    rest ^= divisor << (i - top);
            return value << bits | rest;
        }
    }

    bool QrCode::make(std::string_view text)
    {
        const auto shape = std::find_if(std::begin(kShapes), std::end(kShapes), [&](const Shape &item) { return text.size() <= static_cast<size_t>(item.room()); });

        _size = 0;
        if (text.empty() || shape == std::end(kShapes))
            return false;
        _size = 17 + shape->version * 4;
        _dark.assign(static_cast<size_t>(_size * _size), 0);
        _fixed.assign(_dark.size(), 0);
        drawFixed(shape->version);
        drawFormat(shape->level, 0);
        place(makeWords(text, *shape));

        int best = 0, bestScore = 0;

        for (int mask = 0; mask < 8; mask++)
        {
            flip(mask);
            drawFormat(shape->level, mask);

            const int now = score();

            if (mask == 0 || now < bestScore)
            {
                best = mask;
                bestScore = now;
            }
            flip(mask);
        }
        flip(best);
        drawFormat(shape->level, best);
        return true;
    }

    void QrCode::fix(int x, int y, bool dark)
    {
        if (x < 0 || y < 0 || x >= _size || y >= _size)
            return;
        _dark[index(x, y)] = dark ? 1 : 0;
        _fixed[index(x, y)] = 1;
    }

    void QrCode::drawFixed(int version)
    {
        for (int i = 0; i < _size; i++)
        {
            fix(i, 6, i % 2 == 0);
            fix(6, i, i % 2 == 0);
        }
        for (const auto &corner : { std::pair<int, int>(3, 3), std::pair<int, int>(_size - 4, 3), std::pair<int, int>(3, _size - 4) })
            for (int y = -4; y <= 4; y++)
                for (int x = -4; x <= 4; x++)
                {
                    const int ring = std::max(std::abs(x), std::abs(y));

                    fix(corner.first + x, corner.second + y, ring <= 1 || ring == 3);
                }
        if (version >= 2)
        {
            std::vector<int> centers = { 6, _size - 7 };

            if (version >= 7)
                centers.insert(centers.begin() + 1, _size / 2);
            for (int y : centers)
                for (int x : centers)
                {
                    if ((x == 6 && y == 6) || (x == 6 && y == _size - 7) || (x == _size - 7 && y == 6))
                        continue;
                    for (int dy = -2; dy <= 2; dy++)
                        for (int dx = -2; dx <= 2; dx++)
                            fix(x + dx, y + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
                }
        }
        if (version >= 7)
        {
            const int bits = remainder(version, 12, 0x1F25);

            for (int i = 0; i < 18; i++)
            {
                const bool dark = (bits >> i & 1) != 0;

                fix(i / 3, _size - 11 + i % 3, dark);
                fix(_size - 11 + i % 3, i / 3, dark);
            }
        }
    }

    void QrCode::drawFormat(int level, int mask)
    {
        const int   bits = remainder(level << 3 | mask, 10, 0x537) ^ 0x5412;
        int         left = 0;

        for (int i = 14; i >= 0; i--)
        {
            const bool dark = (bits >> i & 1) != 0;

            if (i >= 7)
            {
                left += left == 6 ? 1 : 0;
                fix(left++, 8, dark);
            }
            else
                fix(8, i == 6 ? 7 : i, dark);
            if (i >= 8)
                fix(8, _size - 15 + i, dark);
            else
                fix(_size - 1 - i, 8, dark);
        }
        fix(8, _size - 8, true);
    }

    void QrCode::place(const std::vector<uint8_t> &words)
    {
        size_t  used = 0;
        int     y = _size - 1, step = -1;

        for (int right = _size - 1; right > 0; right -= right == 8 ? 3 : 2)
        {
            for (; y >= 0 && y < _size; y += step)
                for (int x : { right, right - 1 })
                    if (_fixed[index(x, y)] == 0 && used < words.size() * 8)
                    {
                        _dark[index(x, y)] = static_cast<uint8_t>(words[used / 8] >> (7 - used % 8) & 1);
                        used++;
                    }
            step = -step;
            y += step;
        }
    }

    void QrCode::flip(int mask)
    {
        const auto isFlipped = [mask](int x, int y)
        {
            const int product = x * y;

            switch (mask)
            {
                case 0:     return (y + x) % 2 == 0;
                case 1:     return y % 2 == 0;
                case 2:     return x % 3 == 0;
                case 3:     return (y + x) % 3 == 0;
                case 4:     return (y / 2 + x / 3) % 2 == 0;
                case 5:     return product % 6 == 0;
                case 6:     return (product % 2 + product % 3) % 2 == 0;
                default:    return ((y + x) % 2 + product % 3) % 2 == 0;
            }
        };

        for (int y = 0; y < _size; y++)
            for (int x = 0; x < _size; x++)
                if (_fixed[index(x, y)] == 0 && isFlipped(x, y))
                    _dark[index(x, y)] ^= 1;
    }

    int QrCode::score() const
    {
        static constexpr std::string_view   kFinder = "10111010000", kBackward = "00001011101";
        int                                 total = 0, dark = 0;
        std::string                         line(static_cast<size_t>(_size), '0');

        for (int direction = 0; direction < 2; direction++)
            for (int i = 0; i < _size; i++)
            {
                for (int j = 0; j < _size; j++)
                    line[static_cast<size_t>(j)] = isDark(direction == 0 ? j : i, direction == 0 ? i : j) ? '1' : '0';
                for (size_t start = 0; start < line.size();)
                {
                    const size_t end = std::min(line.find_first_not_of(line[start], start), line.size());

                    if (end - start >= 5)
                        total += static_cast<int>(end - start) - 2;
                    start = end;
                }
                for (std::string_view pattern : { kFinder, kBackward })
                    for (size_t at = line.find(pattern); at != std::string::npos; at = line.find(pattern, at + 1))
                        total += 40;
            }
        for (int y = 0; y < _size; y++)
            for (int x = 0; x < _size; x++)
            {
                const bool now = isDark(x, y);

                dark += now ? 1 : 0;
                if (x + 1 < _size && y + 1 < _size && now == isDark(x + 1, y) && now == isDark(x, y + 1) && now == isDark(x + 1, y + 1))
                    total += 3;
            }
        return total + std::abs(dark * 100 / (_size * _size) - 50) / 5 * 10;
    }
}
