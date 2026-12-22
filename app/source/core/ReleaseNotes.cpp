#include "core/ReleaseNotes.hpp"
#include "core/Json.hpp"
#include "core/SafePath.hpp"
#include "core/Text.hpp"

#include <algorithm>
#include <vector>

namespace core
{
    static constexpr size_t kMaxNotesChars = 20000, kMaxSource = 64 * 1024, kMaxSpan = 1000;

    static bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
    static bool isDigit(char c) { return c >= '0' && c <= '9'; }
    static bool isSpace(char c) { return c == ' ' || c == '\t'; }

    static bool isRepoName(std::string_view text)
    {
        return !text.empty() && text != "." && text != ".."
            && std::all_of(text.begin(), text.end(), [](char c) { return isAlpha(c) || isDigit(c) || c == '-' || c == '_' || c == '.'; });
    }

    std::string releaseApiUrl(std::string_view downloadUrl, std::string_view apiBase)
    {
        constexpr std::string_view      kSite = "https://github.com/";
        std::vector<std::string_view>   parts;

        if (!isAllowedUrl(downloadUrl, false) || downloadUrl.substr(0, kSite.size()) != kSite || downloadUrl.find_first_of("?#") != std::string_view::npos)
            return std::string();
        for (size_t start = kSite.size(); start <= downloadUrl.size();)
        {
            const size_t end = std::min(downloadUrl.find('/', start), downloadUrl.size());

            parts.push_back(downloadUrl.substr(start, end - start));
            start = end + 1;
        }
        if (parts.size() != 6 || !isRepoName(parts[0]) || !isRepoName(parts[1]) || parts[2] != "releases" || parts[3] != "download"
            || parts[4].empty() || parts[4] == "." || parts[4] == ".." || parts[5].empty())
            return std::string();
        return std::string(apiBase) + "/repos/" + std::string(parts[0]) + "/" + std::string(parts[1]) + "/releases/tags/" + std::string(parts[4]);
    }

    bool readReleaseBody(std::string_view json, std::string &out)
    {
        JsonReader  reader(json);
        std::string key;

        out.clear();
        if (!reader.open('{'))
            return false;
        for (bool first = true; reader.nextMember(first, key);)
        {
            Json value;

            if (key != "body")
            {
                if (!reader.skip())
                    return false;
                continue;
            }
            if (!reader.read(value))
                return false;
            out = value.str();
        }
        return reader.ok() && reader.atEnd();
    }

    static std::string dropComments(std::string_view text)
    {
        std::string out;

        for (size_t pos = 0; pos < text.size();)
        {
            const size_t open = text.find("<!--", pos);

            out += text.substr(pos, open == std::string_view::npos ? open : open - pos);
            if (open == std::string_view::npos)
                break;

            const size_t close = text.find("-->", open + 4);

            if (close == std::string_view::npos)
                break;
            pos = close + 3;
        }
        return out;
    }

    static size_t closingOf(std::string_view text, size_t open, char left, char right)
    {
        int depth = 0;

        for (size_t i = open; i < std::min(text.size(), open + kMaxSpan); i++)
        {
            if (text[i] == '\\')
                i++;
            else if (text[i] == left)
                depth++;
            else if (text[i] == right && --depth == 0)
                return i;
        }
        return std::string_view::npos;
    }

    static bool takeEntity(std::string_view text, size_t &pos, std::string &out)
    {
        static constexpr std::pair<std::string_view, char> kEntities[] = {
            { "&amp;", '&' }, { "&lt;", '<' }, { "&gt;", '>' }, { "&quot;", '"' }, { "&#39;", '\'' }, { "&apos;", '\'' }, { "&nbsp;", ' ' } };

        for (const auto &entity : kEntities)
            if (text.substr(pos, entity.first.size()) == entity.first)
            {
                out += entity.second;
                pos += entity.first.size();
                return true;
            }
        return false;
    }

    static bool takeAngle(std::string_view text, size_t &pos, std::string &out)
    {
        const size_t            length = text.substr(pos, kMaxSpan).find('>');
        const std::string_view  inside = length == std::string_view::npos ? std::string_view() : text.substr(pos + 1, length - 1);

        if (inside.empty())
            return false;
        if (inside.find("://") != std::string_view::npos && inside.find(' ') == std::string_view::npos && isAlpha(inside[0]))
            out += inside;
        else if (!isAlpha(inside[0]) && inside[0] != '/' && inside[0] != '!')
            return false;
        else if (toLowerAscii(inside.substr(0, 2)) == "br")
            out += '\n';
        pos += length + 1;
        return true;
    }

    static std::string plainLine(std::string_view text, int depth = 0)
    {
        std::string out;

        for (size_t pos = 0; pos < text.size();)
        {
            const char c = text[pos];
            const bool isImage = c == '!' && pos + 1 < text.size() && text[pos + 1] == '[';

            if (c == '\\' && pos + 1 < text.size() && std::string_view("\\`*_{}[]()#+-.!~<>|").find(text[pos + 1]) != std::string_view::npos)
            {
                out += text[pos + 1];
                pos += 2;
                continue;
            }
            if ((c == '[' || isImage) && depth < 4)
            {
                const size_t open = pos + (isImage ? 1 : 0), close = closingOf(text, open, '[', ']');

                if (close != std::string_view::npos && close + 1 < text.size() && (text[close + 1] == '(' || text[close + 1] == '['))
                {
                    const bool      isInline = text[close + 1] == '(';
                    const size_t    end = closingOf(text, close + 1, isInline ? '(' : '[', isInline ? ')' : ']');

                    if (end != std::string_view::npos)
                    {
                        if (!isImage)
                            out += plainLine(text.substr(open + 1, close - open - 1), depth + 1);
                        pos = end + 1;
                        continue;
                    }
                }
            }
            if ((c == '<' && takeAngle(text, pos, out)) || (c == '&' && takeEntity(text, pos, out)))
                continue;
            if (c == '`' || (c == '~' && text.substr(pos, 2) == "~~") || (c == '_' && text.substr(pos, 2) == "__"))
            {
                pos += c == '`' ? 1 : 2;
                continue;
            }
            if (c == '*')
            {
                const size_t    end = std::min(text.find_first_not_of('*', pos), text.size());
                const bool      isAlone = (pos == 0 || isSpace(text[pos - 1])) && (end == text.size() || isSpace(text[end]));

                if (isAlone)
                    out += text.substr(pos, end - pos);
                pos = end;
                continue;
            }
            out += c;
            pos++;
        }
        return out;
    }

    static bool isRule(std::string_view text)
    {
        size_t marks = 0;

        for (char c : text)
        {
            if (c != '-' && c != '*' && c != '_' && c != '=' && c != '|' && c != ':' && !isSpace(c))
                return false;
            marks += isSpace(c) ? 0 : 1;
        }
        return marks >= 3;
    }

    static bool isEmoji(char32_t c)
    {
        return c > 0xFFFF || c == 0x200D || c == 0x20E3 || c == 0xFE0F || (c >= 0x26A0 && c <= 0x27BF) || (c >= 0x2B00 && c <= 0x2BFF);
    }

    static std::string dropEmoji(const std::string &text)
    {
        std::string out;

        for (size_t pos = 0; pos < text.size();)
        {
            const size_t    start = pos;
            char32_t        c = 0;

            if (!decodeUtf8(text, pos, c))
            {
                pos = std::max(pos, start + 1);
                out.append(text, start, pos - start);
            }
            else if (!isEmoji(c))
                out.append(text, start, pos - start);
            else if (pos < text.size() && text[pos] == ' ' && (out.empty() || out.back() == ' ' || out.back() == '\n'))
                pos++;
        }
        return out;
    }

    std::string plainMarkdown(std::string_view source)
    {
        const std::string   text = dropEmoji(dropComments(source.substr(0, kMaxSource)));
        std::string         out;
        bool                isCode = false;

        for (size_t start = 0; start <= text.size();)
        {
            const size_t        end = std::min(text.find('\n', start), text.size());
            std::string_view    line = std::string_view(text).substr(start, end - start);

            start = end + 1;
            while (!line.empty() && (line.back() == '\r' || isSpace(line.back())))
                line.remove_suffix(1);

            const size_t            indent = std::min(line.find_first_not_of(" \t"), line.size());
            std::string_view        rest = line.substr(indent);

            if (rest.substr(0, 3) == "```" || rest.substr(0, 3) == "~~~")
            {
                isCode = !isCode;
                continue;
            }
            if (isCode)
            {
                out += std::string(line) + "\n";
                continue;
            }
            while (!rest.empty() && rest[0] == '>')
            {
                rest.remove_prefix(1);
                while (!rest.empty() && isSpace(rest[0]))
                    rest.remove_prefix(1);
            }
            if (isRule(rest))
                continue;

            const size_t marks = std::min(rest.find_first_not_of('#'), rest.size());

            if (marks >= 1 && marks <= 6 && (marks == rest.size() || isSpace(rest[marks])))
            {
                rest.remove_prefix(marks);
                while (!rest.empty() && isSpace(rest[0]))
                    rest.remove_prefix(1);
                while (!rest.empty() && rest.back() == '#')
                    rest.remove_suffix(1);
            }

            std::string head(std::min<size_t>(indent, 8), ' ');

            if (rest.size() >= 2 && (rest[0] == '*' || rest[0] == '+' || rest[0] == '-') && isSpace(rest[1]))
            {
                head += "- ";
                rest.remove_prefix(2);
            }

            const std::string plain = plainLine(rest);

            if (!rest.empty() && plain.find_first_not_of(" \n") == std::string::npos)
                continue;
            out += (plain.empty() ? std::string() : head + plain) + "\n";
        }

        std::string tidy;
        size_t      breaks = 2;

        for (char c : out)
        {
            breaks = c == '\n' ? breaks + 1 : 0;
            if (breaks <= 2)
                tidy += c;
        }
        tidy = cleanText(tidy, kMaxNotesChars, true);
        tidy.erase(tidy.find_last_not_of(" \n") + 1);
        return tidy;
    }
}
