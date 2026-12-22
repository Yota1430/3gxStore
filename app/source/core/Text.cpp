#include "core/Text.hpp"

namespace core
{
    bool decodeUtf8(std::string_view text, size_t &pos, char32_t &out)
    {
        if (pos >= text.size())
            return false;

        const unsigned char lead = static_cast<unsigned char>(text[pos]);
        size_t      extra = 0;
        char32_t    value = 0;
        char32_t    lowest = 0;

        if (lead < 0x80)
        {
            out = lead;
            pos++;
            return true;
        }
        if ((lead & 0xE0) == 0xC0)      { extra = 1; value = lead & 0x1F; lowest = 0x80; }
        else if ((lead & 0xF0) == 0xE0) { extra = 2; value = lead & 0x0F; lowest = 0x800; }
        else if ((lead & 0xF8) == 0xF0) { extra = 3; value = lead & 0x07; lowest = 0x10000; }
        else
        {
            pos++;
            return false;
        }

        if (text.size() - pos <= extra)
        {
            pos++;
            return false;
        }
        for (size_t i = 1; i <= extra; i++)
        {
            const unsigned char next = static_cast<unsigned char>(text[pos + i]);

            if ((next & 0xC0) != 0x80)
            {
                pos++;
                return false;
            }
            value = (value << 6) | (next & 0x3F);
        }
        if (value < lowest || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
        {
            pos++;
            return false;
        }
        pos += extra + 1;
        out = value;
        return true;
    }

    void appendUtf8(std::string &out, char32_t c)
    {
        if (c < 0x80)
            out += static_cast<char>(c);
        else if (c < 0x800)
        {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
        else if (c < 0x10000)
        {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
        else
        {
            out += static_cast<char>(0xF0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }

    bool isValidUtf8(std::string_view text)
    {
        char32_t c;

        for (size_t pos = 0; pos < text.size();)
            if (!decodeUtf8(text, pos, c))
                return false;
        return true;
    }

    std::string firstChar(std::string_view text)
    {
        std::string out;
        char32_t    c;

        for (size_t pos = 0; pos < text.size();)
            if (decodeUtf8(text, pos, c))
            {
                appendUtf8(out, c);
                break;
            }
        return out;
    }

    size_t countChars(std::string_view text)
    {
        size_t      count = 0;
        char32_t    c;

        for (size_t pos = 0; pos < text.size();)
            if (decodeUtf8(text, pos, c))
                count++;
        return count;
    }

    std::string toLowerAscii(std::string_view text)
    {
        std::string out(text);

        for (char &c : out)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        return out;
    }

    std::string foldCase(std::string_view text)
    {
        std::string out;
        char32_t    c;

        out.reserve(text.size());
        for (size_t pos = 0; pos < text.size();)
        {
            const size_t start = pos;

            if (!decodeUtf8(text, pos, c))
            {
                out += text[start];
                continue;
            }
            if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x391 && c <= 0x3A9) || (c >= 0x410 && c <= 0x42F)
                || (c >= 0xFF21 && c <= 0xFF3A))
                c += 0x20;
            else if (c >= 0x400 && c <= 0x40F)
                c += 0x50;
            appendUtf8(out, c);
        }
        return out;
    }

    std::string cleanText(std::string_view text, size_t maxChars, bool keepNewline)
    {
        std::string out;
        size_t      count = 0;
        char32_t    c;

        for (size_t pos = 0; pos < text.size() && count < maxChars;)
        {
            if (!decodeUtf8(text, pos, c))
                continue;
            if (c == '\t' || (c == '\n' && !keepNewline))
                c = ' ';
            if ((c < 0x20 && c != '\n') || (c >= 0x7F && c < 0xA0))
                continue;
            if ((c >= 0x200B && c <= 0x200F) || (c >= 0x2028 && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069) || c == 0xFEFF)
                continue;
            appendUtf8(out, c);
            count++;
        }
        return out;
    }

    static const char32_t kHalfKana[] =
        U"をぁぃぅぇぉゃゅょっーあいうえおかきくけこさしすせそたちつてとなにぬねのはひふへほまみむめもやゆよらりるれろわん\u3099\u309A";

    static_assert(sizeof(kHalfKana) / sizeof(kHalfKana[0]) - 1 == 0xFF9F - 0xFF66 + 1, "半角カタカナの表の数");

    static char32_t addVoicedMark(char32_t base, bool semi)
    {
        if (semi)
            return (base >= U'は' && base <= U'ほ' && (base - U'は') % 3 == 0) ? base + 2 : 0;
        if (base == U'う')
            return U'ゔ';
        if (base >= U'か' && base <= U'ぢ' && (base - U'か') % 2 == 0)
            return base + 1;
        if (base == U'つ' || base == U'て' || base == U'と')
            return base + 1;
        if (base >= U'は' && base <= U'ほ' && (base - U'は') % 3 == 0)
            return base + 1;
        return 0;
    }

    std::string foldForSearch(std::string_view text)
    {
        std::u32string  chars;
        char32_t        c;

        for (size_t pos = 0; pos < text.size();)
        {
            if (!decodeUtf8(text, pos, c))
                continue;

            if (c >= 0xFF01 && c <= 0xFF5E)
                c -= 0xFEE0;
            else if (c >= 0xFF66 && c <= 0xFF9F)
                c = kHalfKana[c - 0xFF66];
            else if (c >= 0x30A1 && c <= 0x30F6)
                c -= 0x60;
            else if (c == 0x30FD || c == 0x30FE)
                c -= 0x60;
            else if (c == 0x301C)
                c = '~';
            else if (c == 0xFF65)
                c = 0x30FB;
            else if (c == 0x309B || c == 0x309C)
                c -= 2;

            if (c <= 0x20 || c == 0xA0 || c == 0x3000)
                continue;
            if (c >= 'A' && c <= 'Z')
                c += 'a' - 'A';

            if ((c == 0x3099 || c == 0x309A) && !chars.empty())
            {
                const char32_t joined = addVoicedMark(chars.back(), c == 0x309A);

                if (joined != 0)
                {
                    chars.back() = joined;
                    continue;
                }
            }
            chars += c;
        }

        std::string out;

        for (char32_t ch : chars)
            appendUtf8(out, ch);
        return out;
    }

    bool matchesFolded(std::string_view foldedHaystack, std::string_view foldedNeedle)
    {
        return !foldedNeedle.empty() && foldedHaystack.find(foldedNeedle) != std::string_view::npos;
    }

    static bool isNoLineStart(char32_t c)
    {
        static const std::u32string_view kSet = U"、。，．,.・:;!?！？)]}）」』】〕》〉ーぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮ…~";

        return kSet.find(c) != std::u32string_view::npos;
    }

    static bool isWordChar(char32_t c)
    {
        return (c > 0x20 && c < 0x7F) || (c >= 0xC0 && c < 0x250) || c == 0x2019;
    }

    static bool canBreak(char32_t before, char32_t after)
    {
        if (before == ' ' || after == ' ')
            return true;
        return !(isWordChar(before) && isWordChar(after)) && !isNoLineStart(after);
    }

    std::vector<std::string> wrapText(std::string_view text, float maxWidth, const CharWidth &width)
    {
        std::vector<std::string>    lines;
        std::u32string              line;
        float                       lineWidth = 0;

        const auto flush = [&](size_t count)
        {
            std::string out;

            for (size_t i = 0; i < count; i++)
                appendUtf8(out, line[i]);
            out.erase(out.find_last_not_of(' ') + 1);
            lines.push_back(out);
            line.erase(0, count);
            while (!line.empty() && line[0] == ' ')
                line.erase(0, 1);
            lineWidth = 0;
            for (char32_t ch : line)
                lineWidth += width(ch);
        };

        char32_t c;

        for (size_t pos = 0; pos < text.size();)
        {
            if (!decodeUtf8(text, pos, c) || c == '\r')
                continue;
            if (c == '\n')
            {
                flush(line.size());
                continue;
            }

            const float w = width(c);

            if (!line.empty() && lineWidth + w > maxWidth)
            {
                size_t      cut = line.size();
                char32_t    after = c;

                while (cut > 0 && !canBreak(line[cut - 1], after))
                    after = line[--cut];
                if (cut == 0)
                    cut = line.size();
                flush(cut);
            }
            if (line.empty() && c == ' ' && !lines.empty())
                continue;
            line += c;
            lineWidth += w;
        }
        if (!line.empty() || lines.empty())
            flush(line.size());
        return lines;
    }

    std::string ellipsize(std::string_view text, float maxWidth, const CharWidth &width)
    {
        const float dots = width('.') * 3;
        std::string out;
        size_t      fit = 0;
        float       total = 0;
        char32_t    c;

        for (size_t pos = 0; pos < text.size();)
        {
            if (!decodeUtf8(text, pos, c))
                continue;
            total += width(c);
            if (total > maxWidth)
                return out.substr(0, fit) + "...";
            appendUtf8(out, c);
            if (total + dots <= maxWidth)
                fit = out.size();
        }
        return out;
    }
}
