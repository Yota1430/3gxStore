#include "core/SafePath.hpp"
#include "core/Text.hpp"

#include <vector>

namespace core
{
    static constexpr std::string_view   kTitleMark = "{title}/";
    static constexpr size_t             kMaxPath = kMaxRecordPath;

    static bool isHexDigit(char c)
    {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    }

    bool isTitleId(std::string_view text)
    {
        if (text.size() != 16)
            return false;
        for (char c : text)
            if (!isHexDigit(c))
                return false;
        return true;
    }

    std::string normalizeTitleId(std::string_view text)
    {
        std::string out(text);

        for (char &c : out)
            if (c >= 'a' && c <= 'z')
                c = static_cast<char>(c - 'a' + 'A');
        return out;
    }

    bool isSafeFileName(std::string_view name)
    {
        if (name.empty() || name.back() == '.' || name.back() == ' ')
            return false;
        for (size_t i = 0; i < name.size(); i++)
        {
            const unsigned char c = static_cast<unsigned char>(name[i]);

            if (c < 0x20 || c == 0x7F)
                return false;
            if (std::string_view("\\/:*?\"<>|{}").find(static_cast<char>(c)) != std::string_view::npos)
                return false;
            if (c == '~' && i + 1 < name.size() && name[i + 1] >= '0' && name[i + 1] <= '9')
                return false;
        }
        return true;
    }

    static bool splitSafe(std::string_view path, std::vector<std::string_view> &parts)
    {
        if (path.empty() || path.size() > kMaxPath || !isValidUtf8(path))
            return false;

        size_t start = 0;

        for (;;)
        {
            const size_t            end = path.find('/', start);
            const std::string_view  part = path.substr(start, end == std::string_view::npos ? end : end - start);

            if (!isSafeFileName(part))
                return false;
            parts.push_back(part);
            if (end == std::string_view::npos)
                return true;
            start = end + 1;
        }
    }

    static std::string extensionOf(std::string_view name)
    {
        const size_t dot = name.rfind('.');

        return dot == std::string_view::npos || dot == 0 ? std::string() : toLowerAscii(name.substr(dot));
    }

    static bool isPluginName(std::string_view name)
    {
        return isSafeFileName(name) && extensionOf(name) == ".3gx";
    }

    static bool isDataPath(std::string_view path)
    {
        static constexpr std::string_view   kAllowed[] = { ".bmp", ".txt", ".bin", ".png", ".cwav", ".bcwav", ".inv", ".json", ".lang", ".dat", ".cfg", ".ini" };
        std::vector<std::string_view>       parts;

        if (!splitSafe(path, parts))
            return false;
        for (std::string_view part : parts)
            if (isTitleId(part) || extensionOf(part) == ".3gx")
                return false;

        const std::string extension = extensionOf(parts.back());

        for (std::string_view allowed : kAllowed)
            if (extension == allowed)
                return true;
        return false;
    }

    PathKind checkCatalogPath(std::string_view path)
    {
        if (path.size() > kMaxPath || !isValidUtf8(path))
            return PathKind::Invalid;
        if (path.substr(0, kTitleMark.size()) == kTitleMark)
        {
            const std::string_view rest = path.substr(kTitleMark.size());

            if (rest.size() + 17 > kMaxPath)
                return PathKind::Invalid;
            return isPluginName(rest) ? PathKind::Plugin : isDataPath(rest) ? PathKind::Data : PathKind::Invalid;
        }
        return isDataPath(path) ? PathKind::Data : PathKind::Invalid;
    }

    PathKind checkInstalledPath(std::string_view path, std::string_view titleId)
    {
        std::vector<std::string_view> parts;

        if (!isTitleId(titleId) || !splitSafe(path, parts))
            return PathKind::Invalid;
        if (titleId == kAnyTitleId)
        {
            if (path == kDefaultPlugin)
                return PathKind::Plugin;
        }
        else if (parts.size() >= 2 && normalizeTitleId(parts[0]) == normalizeTitleId(titleId))
        {
            const std::string_view rest = path.substr(parts[0].size() + 1);

            return isPluginName(rest) ? PathKind::Plugin : isDataPath(rest) ? PathKind::Data : PathKind::Invalid;
        }
        return isDataPath(path) ? PathKind::Data : PathKind::Invalid;
    }

    PathKind checkRecordPath(std::string_view path, std::string_view titleId)
    {
        const PathKind kind = checkInstalledPath(path, titleId);

        if (kind != PathKind::Invalid || path.size() > kMaxPath || !isValidUtf8(path) || !isTitleId(titleId))
            return kind;

        std::string_view rest = path;

        if (titleId != kAnyTitleId)
        {
            if (path.size() < 18 || path[16] != '/' || normalizeTitleId(path.substr(0, 16)) != normalizeTitleId(titleId))
                return PathKind::Invalid;
            rest.remove_prefix(17);
        }
        if (extensionOf(rest) == ".bk")
            rest.remove_suffix(3);
        return isPluginName(rest) ? PathKind::Plugin : PathKind::Invalid;
    }

    std::string pathInside(std::string_view path, std::string_view folder)
    {
        const std::string prefix = foldCase(folder) + "/";

        return path.size() > prefix.size() && foldCase(path.substr(0, prefix.size())) == prefix ? std::string(path.substr(prefix.size())) : std::string();
    }

    std::string resolveCatalogPath(std::string_view path, std::string_view titleId)
    {
        const PathKind kind = checkCatalogPath(path);

        if (kind == PathKind::Invalid || !isTitleId(titleId))
            return std::string();

        std::string out(path);

        if (path.substr(0, kTitleMark.size()) == kTitleMark)
        {
            if (titleId != kAnyTitleId)
                out = normalizeTitleId(titleId) + "/" + std::string(path.substr(kTitleMark.size()));
            else if (kind == PathKind::Plugin)
                out = kDefaultPlugin;
            else
                return std::string();
        }
        return checkInstalledPath(out, titleId) == kind ? out : std::string();
    }

    bool isAllowedUrl(std::string_view url, bool allowLocalHttp)
    {
        if (url.size() > 2000)
            return false;
        for (char ch : url)
        {
            const unsigned char c = static_cast<unsigned char>(ch);

            if (c <= 0x20 || c >= 0x7F || c == '\\' || c == '"' || c == '<' || c == '>')
                return false;
        }

        constexpr std::string_view  https = "https://";
        constexpr std::string_view  http = "http://";
        const bool                  secure = url.substr(0, https.size()) == https;

        if (!secure && !(allowLocalHttp && url.substr(0, http.size()) == http))
            return false;

        const std::string_view  rest = url.substr(secure ? https.size() : http.size());
        const std::string_view  authority = rest.substr(0, rest.find_first_of("/?#"));
        const size_t            colon = authority.find(':');
        const std::string_view  host = authority.substr(0, colon);

        if (host.empty())
            return false;
        for (char c : host)
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
                return false;
        if (colon != std::string_view::npos)
        {
            const std::string_view port = authority.substr(colon + 1);

            if (port.empty() || port.size() > 5)
                return false;
            for (char c : port)
                if (c < '0' || c > '9')
                    return false;
        }
        return secure || host == "127.0.0.1";
    }

    bool isSha256(std::string_view text)
    {
        if (text.size() != 64)
            return false;
        for (char c : text)
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
                return false;
        return true;
    }
}
