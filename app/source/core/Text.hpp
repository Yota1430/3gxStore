#pragma once
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace core
{
    bool        decodeUtf8(std::string_view text, size_t &pos, char32_t &out);
    void        appendUtf8(std::string &out, char32_t c);
    bool        isValidUtf8(std::string_view text);
    std::string firstChar(std::string_view text);
    size_t      countChars(std::string_view text);

    std::string toLowerAscii(std::string_view text);
    std::string foldCase(std::string_view text);

    std::string cleanText(std::string_view text, size_t maxChars, bool keepNewline = false);

    std::string foldForSearch(std::string_view text);

    bool        matchesFolded(std::string_view foldedHaystack, std::string_view foldedNeedle);

    using CharWidth = std::function<float(char32_t)>;

    std::vector<std::string>    wrapText(std::string_view text, float maxWidth, const CharWidth &width);

    std::string ellipsize(std::string_view text, float maxWidth, const CharWidth &width);
}
