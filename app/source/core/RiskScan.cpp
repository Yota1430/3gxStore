#include "core/RiskScan.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace core
{
    static constexpr uint32_t   kBase = 0x07000100, kMaxSize = 16 * 1024 * 1024, kMinCode = 4096, kNone = 0xFFFFFFFF;
    static constexpr size_t     kMaxPath = 256;
    static constexpr int        kMinFolders = 4;
    static constexpr double     kMaxEntropy = 7.2;

    struct Pattern
    {
        std::string_view    text;
        Risk                risk;
        bool                isWholeName;
    };

    static constexpr Pattern kPaths[] = {
        { "luma/pin", kRiskPin, false }, { "luma\\pin", kRiskPin, false }, { "pin.bin", kRiskPin, true },
        { "luma/config.bin", kRiskLumaConfig, false }, { "luma\\config.bin", kRiskLumaConfig, false },
        { "luma/config.ini", kRiskLumaIni, false }, { "luma\\config.ini", kRiskLumaIni, false },
        { "boot.firm", kRiskBoot, false }, { "boot9strap", kRiskBoot, false }, { "arm9loaderhax", kRiskBoot, false },
        { "luma/payloads", kRiskBoot, false }, { "luma\\payloads", kRiskBoot, false },
        { "nand:/", kRiskNand, false }, { "ctrnand", kRiskNand, false }, { "twln:/", kRiskNand, false },
    };

    static constexpr std::string_view kPinHeader("PINF\x01\x00", 6);

    static constexpr std::pair<std::string_view, Risk> kMasked[] = {
        { "luma/pin.bin", kRiskPin }, { "luma/config.bin", kRiskLumaConfig }, { "/boot.firm", kRiskBoot }, { "boot9strap", kRiskBoot },
        { "nand:/", kRiskNand }, { "nintendo 3ds", kRiskWipe }, { "Nintendo 3DS", kRiskWipe },
    };

    static constexpr std::string_view kFolders[] = { "nintendo 3ds", "3ds", "luma", "cias", "cheats", "gm9", "dcim", "boot9strap", "files9", "ciangel", "private" };

    static constexpr std::pair<uint32_t, Risk> kCommands[] = {
        { 0x1234567D, kRiskNand }, { 0x1234567E, kRiskNand }, { 0x567890AB, kRiskNand }, { 0x567890AC, kRiskNand }, { 0x567890AE, kRiskNand },
        { 0x567890AF, kRiskNand }, { 0x08420040, kRiskNand }, { 0x08430000, kRiskNand }, { 0x04020082, kRiskNand }, { 0x08020082, kRiskNand },
        { 0x08060000, kRiskNand }, { 0x000400C0, kRiskNand }, { 0x000410C0, kRiskNand }, { 0x00210080, kRiskNand }, { 0x040100C0, kRiskNand },
        { 0x08410000, kRiskWipe },
    };

    static char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

    static bool isNameChar(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }

    static uint32_t wordAt(std::string_view data, size_t at)
    {
        uint32_t word;

        std::memcpy(&word, data.data() + at, sizeof(word));
        return word;
    }

    class Finder
    {
    public:
        void add(std::string_view text, bool isAnyCase)
        {
            for (size_t i = 0; i < _heads.size(); i++)
                for (int c = 0; c < 256; c++)
                    if (static_cast<char>(c) == text[i] || (isAnyCase && lower(static_cast<char>(c)) == text[i]))
                        _heads[i][c] |= 1u << _count;
            _count++;
        }

        uint32_t match(uint8_t a, uint8_t b, uint8_t c) const { return _heads[0][a] & _heads[1][b] & _heads[2][c]; }

    private:
        std::array<std::array<uint32_t, 256>, 3>    _heads = {};
        int                                         _count = 0;
    };

    struct Image
    {
        struct Part
        {
            uint32_t offset = 0, size = 0;
        };

        explicit Image(std::string_view data)
        {
            const auto u32 = [data](size_t at) { return wordAt(data, at); };

            if (data.size() < 0x94)
                return;
            if (data.substr(0, 8) == "3GX$0001")
            {
                parts[0] = { u32(0x10), u32(0x0C) };
                if (u32(0x18) == u32(0x10) + u32(0x0C))
                {
                    parts[1] = { u32(0x18), u32(0x14) };
                    parts[2] = { u32(0x20), u32(0x1C) };
                }
            }
            else if (data.substr(0, 8) == "3GX$0002" || data.substr(0, 8) == "3GX$0003")
                for (size_t i = 0; i < parts.size(); i++)
                    parts[i] = { u32(0x58 + 4 * i), u32(0x64 + 4 * i) };
            for (const Part &part : parts)
                if (part.offset > data.size() || part.size > data.size() - part.offset)
                {
                    parts = {};
                    return;
                }

            size_t size = 0;

            for (const Part &part : parts)
                size += part.size;
            code = parts[0].size / 4;
            words.resize(size / 4);
            size = 0;
            for (const Part &part : parts)
            {
                const size_t count = std::min<size_t>(part.size, words.size() * 4 - size);

                if (count != 0)
                    std::memcpy(reinterpret_cast<char *>(words.data()) + size, data.data() + part.offset, count);
                size += count;
            }
        }

        uint32_t address(size_t offset) const
        {
            uint32_t start = kBase;

            for (const Part &part : parts)
            {
                if (offset >= part.offset && offset - part.offset < part.size)
                    return start + static_cast<uint32_t>(offset - part.offset);
                start += part.size;
            }
            return kNone;
        }

        std::string text(uint32_t address) const
        {
            std::string out;

            for (uint32_t at = address - kBase; address >= kBase && at / 4 < words.size() && out.size() < 4; at++)
            {
                const char c = static_cast<char>(words[at / 4] >> (at % 4 * 8));

                if (c == '\0')
                    break;
                out += c;
            }
            return out;
        }

        static uint32_t literalOf(uint32_t word, uint32_t i)
        {
            if ((word & 0x0F7F0000) != 0x051F0000 || (word & 3) != 0)
                return kNone;

            const uint32_t distance = (word & 0xFFF) >> 2;

            if ((word & 0x00800000) != 0)
                return i + 2 + distance;
            return i + 2 >= distance ? i + 2 - distance : kNone;
        }

        std::vector<uint32_t> loads(uint32_t literal) const
        {
            std::vector<uint32_t> found;

            for (uint32_t i = literal > 1025 ? literal - 1025 : 0; i < std::min(literal, code); i++)
                if (literalOf(words[i], i) == literal)
                    found.push_back(i);
            return found;
        }

        uint32_t function(uint32_t i) const
        {
            for (; i != kNone; i--)
                if ((words[i] & 0xFFFF4000) == 0xE92D4000 || (words[i] & 0xFFFFFFF0) == 0xE52DE000)
                    return i;
            return kNone;
        }

        bool isUsed(uint32_t start) const
        {
            for (uint32_t i = 0; i < words.size(); i++)
            {
                const uint32_t word = words[i];

                if (word == kBase + start * 4)
                    return true;
                if (i < code && word >> 28 != 15 && (word & 0x0E000000) == 0x0A000000
                    && ((i + 2 + (word & 0xFFFFFF) - start) & 0xFFFFFF) == 0)
                    return true;
            }
            return false;
        }

        std::array<Part, 3>     parts = {};
        std::vector<uint32_t>   words;
        uint32_t                code = 0;
    };

    struct Range
    {
        uint32_t    first, last;

        bool        has(uint32_t address) const { return address >= first && address <= last; }
    };

    struct Value
    {
        enum Kind { None, Number, Address, Stack } kind = None;
        uint32_t    number = 0;

        bool        is(Kind other, uint32_t value) const { return kind == other && number == value; }
    };

    static bool onlyReads(const Image &image, uint32_t load, const Range &path)
    {
        std::array<Value, 16>   regs = {};
        Value                   buffer;
        uint32_t                i = image.function(load);

        for (; i < std::min(load + 24, image.code); i++)
        {
            const uint32_t  word = image.words[i], rd = word >> 12 & 15, rn = word >> 16 & 15, turn = word >> 7 & 30, literal = Image::literalOf(word, i);
            const uint32_t  number = turn == 0 ? word & 0xFF : (word & 0xFF) >> turn | (word & 0xFF) << (32 - turn);
            const bool      isAlways = word >> 28 == 14;

            if (word >> 28 == 15)
                return false;
            if ((word & 0x0F000000) == 0x0B000000)
            {
                if (i > load)
                {
                    if (buffer.kind == Value::None)
                    {
                        if (regs[0].kind == Value::Address && path.has(regs[0].number))
                        {
                            const std::string mode = regs[1].kind == Value::Address ? image.text(regs[1].number) : "";

                            return mode == "r" || mode == "rb";
                        }
                        if (regs[1].kind != Value::Address || !path.has(regs[1].number) || regs[0].kind != Value::Stack)
                            return false;
                        buffer = regs[0];
                    }
                    else if (regs[0].is(Value::Stack, buffer.number))
                        return false;
                    else if (regs[1].is(Value::Stack, buffer.number))
                        return regs[2].is(Value::Number, 1);
                }
                for (int r : { 0, 1, 2, 3, 12, 14 })
                    regs[r] = {};
            }
            else if ((word & 0x0E000000) == 0x0A000000)
            {
                if (i > load)
                    return false;
            }
            else if (literal != kNone)
                regs[rd] = isAlways && literal < image.words.size() ? Value { Value::Address, image.words[literal] } : Value {};
            else if ((word & 0x0FFF0000) == 0x03A00000)
                regs[rd] = isAlways ? Value { Value::Number, number } : Value {};
            else if ((word & 0x0FFF0FF0) == 0x01A00000)
                regs[rd] = isAlways ? regs[word & 15] : Value {};
            else if ((word & 0x0FFF0000) == 0x028D0000)
                regs[rd] = isAlways ? Value { Value::Stack, number } : Value {};
            else if ((word & 0x0C000000) == 0x04000000)
            {
                if ((word & 0x00100000) != 0)
                    regs[rd] = {};
                if ((word & 0x01200000) != 0x01000000)
                    regs[rn] = {};
            }
            else if ((word & 0x0C000000) == 0)
            {
                regs[rd] = {};
                if ((word & 0x0F0000F0) == 0x90 || (word & 0x0F0000F0) == 0x01000090)
                    regs[rn] = {};
                if ((word & 0x0E0000F0) == 0xD0)
                    regs[rd ^ 1] = {};
            }
            else if ((word & 0x0E100000) == 0x08100000)
            {
                for (int r = 0; r < 16; r++)
                    if ((word >> r & 1) != 0)
                        regs[r] = {};
            }
            else if ((word & 0x0C000000) == 0x0C000000)
                regs[rd] = {};
        }
        return false;
    }

    static bool isHarmless(const Image &image, size_t first, size_t start)
    {
        const Range path = { image.address(first), image.address(start) };
        bool        isLoaded = false;

        if (path.first == kNone || path.last == kNone)
            return false;
        for (uint32_t i = 0; i < image.words.size(); i++)
        {
            if (!path.has(image.words[i]))
                continue;

            const std::vector<uint32_t> loads = image.loads(i);

            if (loads.empty() || !std::all_of(loads.begin(), loads.end(), [&](uint32_t load) { return onlyReads(image, load, path); }))
                return false;
            isLoaded = true;
        }
        return isLoaded;
    }

    static bool isNamed(const Image &image, size_t start)
    {
        const uint32_t address = image.address(start);

        for (uint32_t i = 0; address != kNone && i < image.words.size(); i++)
            if (image.words[i] == address && !image.loads(i).empty())
                return true;
        return false;
    }

    static bool isPathChar(char c) { return c >= 0x21 && c <= 0x7E; }

    static bool findPath(std::string_view data, size_t start, size_t length, size_t step, const Image *image, size_t &first)
    {
        for (size_t i = 0; start + i * step < data.size() && i < length + kMaxPath; i++)
        {
            const char c = data[start + i * step];

            if (i >= length && c == '\0')
                break;
            if (!isPathChar(c))
                return false;
        }

        size_t count = 0;

        while (start >= (count + 1) * step && count < kMaxPath && isPathChar(data[start - (count + 1) * step]))
            count++;
        first = start - count * step;
        if (first < step || count == kMaxPath || data[first - step] == '\0')
            return true;
        if (image == nullptr)
            return false;

        const Range path = { image->address(first), image->address(start) };

        return path.first != kNone && path.last != kNone
            && std::any_of(image->words.begin(), image->words.end(), [&](uint32_t word) { return path.has(word); });
    }

    static bool hasText(std::string_view data, size_t at, size_t step, std::string_view text)
    {
        if (at + (text.size() - 1) * step >= data.size())
            return false;
        for (size_t i = 0; i < text.size(); i++)
            if (lower(data[at + i * step]) != text[i])
                return false;
        return true;
    }

    static bool isFolder(std::string_view data, size_t at, std::string_view folder, const Image &image)
    {
        size_t end = at + 1 + folder.size(), start = at;

        if (!hasText(data, at + 1, 1, folder))
            return false;
        if (end < data.size() && data[end] == '/')
            end++;
        if (end >= data.size() || data[end] != '\0')
            return false;
        for (std::string_view drive : { "sdmc:", "0:" })
            if (at >= drive.size() && hasText(data, at - drive.size(), 1, drive))
                start = at - drive.size();
        return start != 0 && data[start - 1] == '\0' && isNamed(image, start);
    }

    static uint8_t scanPaths(std::string_view data, size_t step, const Image *image)
    {
        constexpr size_t    kPathCount = std::size(kPaths);
        Finder              finder;
        uint8_t             risks = 0;
        uint32_t            folders = 0;
        const uint8_t       *bytes = reinterpret_cast<const uint8_t *>(data.data());

        for (const Pattern &pattern : kPaths)
            finder.add(pattern.text, true);
        if (image != nullptr)
        {
            finder.add(kPinHeader, false);
            for (std::string_view folder : kFolders)
                finder.add("/" + std::string(folder), true);
        }
        for (size_t at = 0; at + 2 * step < data.size(); at++)
        {
            uint32_t found = finder.match(bytes[at], bytes[at + step], bytes[at + 2 * step]);

            for (size_t i = 0; found != 0; i++, found >>= 1)
            {
                if ((found & 1) == 0)
                    continue;
                if (i == kPathCount)
                {
                    if (data.substr(at, kPinHeader.size()) == kPinHeader)
                        risks |= kRiskPin;
                }
                else if (i > kPathCount)
                {
                    const uint32_t bit = 1u << (i - kPathCount - 1);

                    if ((folders & bit) == 0 && isFolder(data, at, kFolders[i - kPathCount - 1], *image))
                        folders |= bit;
                }
                else
                {
                    const Pattern   &pattern = kPaths[i];
                    size_t          first = 0;

                    if ((risks & pattern.risk) == 0 && hasText(data, at, step, pattern.text)
                        && (!pattern.isWholeName || at < step || !isNameChar(lower(data[at - step])))
                        && findPath(data, at, pattern.text.size(), step, image, first)
                        && (image == nullptr || !isHarmless(*image, first, at)))
                        risks |= pattern.risk;
                }
            }
        }
        if (__builtin_popcount(folders) >= kMinFolders)
            risks |= kRiskWipe;
        return risks;
    }

    static uint8_t scanMasked(std::string_view data)
    {
        const auto  xorStep = [](char from, char to) { return static_cast<uint8_t>(to ^ from); };
        const auto  addStep = [](char from, char to) { return static_cast<uint8_t>(to - from); };
        const auto  steps = [](std::string_view text, const auto &step)
        {
            std::string out;

            for (size_t i = 1; i < text.size(); i++)
                out += static_cast<char>(step(text[i - 1], text[i]));
            return out;
        };
        const auto  scan = [&](const auto &step)
        {
            Finder  finder;
            uint8_t risks = 0, a = 0, b = 0;

            for (const auto &masked : kMasked)
                finder.add(steps(masked.first, step), false);
            for (size_t at = 0; at + 1 < data.size(); at++)
            {
                const uint8_t   c = step(data[at], data[at + 1]);
                uint32_t        found = at >= 2 ? finder.match(a, b, c) : 0;

                a = b;
                b = c;
                for (size_t i = 0; found != 0; i++, found >>= 1)
                {
                    const std::string_view  wanted = kMasked[i].first;
                    const std::string_view  seen = data.substr(at - 2, wanted.size());

                    if ((found & 1) != 0 && seen.size() == wanted.size() && (seen[0] | 0x20) != (wanted[0] | 0x20) && steps(seen, step) == steps(wanted, step))
                        risks |= kMasked[i].second;
                }
            }
            return risks;
        };

        return scan(xorStep) | scan(addStep);
    }

    static uint8_t scanCommands(const Image &image)
    {
        std::array<bool, 256>   isStart = {};
        uint8_t                 risks = 0;

        for (const auto &command : kCommands)
            isStart[command.first >> 16 & 0xFF] = true;
        for (uint32_t i = 0; i < image.code; i++)
        {
            if (!isStart[image.words[i] >> 16 & 0xFF])
                continue;
            for (const auto &command : kCommands)
            {
                if (image.words[i] != command.first || (risks & command.second) != 0)
                    continue;
                for (uint32_t load : image.loads(i))
                {
                    const uint32_t start = image.function(load);

                    if (start == kNone || image.isUsed(start))
                        risks |= command.second;
                }
            }
        }
        return risks;
    }

    static bool isEncrypted(const Image &image)
    {
        std::array<uint32_t, 256>   counts = {};
        const double                total = image.code * 4.0;
        double                      entropy = 0;

        if (image.code * 4 < kMinCode)
            return false;
        for (uint32_t i = 0; i < image.code; i++)
            for (int shift = 0; shift < 32; shift += 8)
                counts[image.words[i] >> shift & 0xFF]++;
        for (uint32_t count : counts)
            if (count != 0)
                entropy -= count / total * std::log2(count / total);
        return entropy > kMaxEntropy;
    }

    static bool isByYota(std::string_view data)
    {
        if (data.size() < 0x94 || (data.substr(0, 8) != "3GX$0002" && data.substr(0, 8) != "3GX$0003"))
            return false;

        const uint32_t length = wordAt(data, 0x10), offset = wordAt(data, 0x14);

        return length >= 5 && offset <= data.size() && data.size() - offset >= 5 && data.substr(offset, 5) == std::string_view("Yota\0", 5);
    }

    bool scanRisks(ByteSource &source, uint8_t &risks)
    {
        const uint32_t size = source.size();

        risks = 0;
        if (size > kMaxSize)
            return false;

        std::string data(size, '\0');

        if (size != 0 && !source.read(0, data.data(), size))
            return false;

        const Image image(data);

        risks = scanPaths(data, 1, &image) | scanPaths(data, 2, nullptr) | scanMasked(data) | scanCommands(image);
        if (isEncrypted(image))
            risks |= kRiskHidden;
        if (isByYota(data))
            risks &= static_cast<uint8_t>(~(kRiskLumaIni | kRiskBoot | kRiskNand));
        return true;
    }
}
