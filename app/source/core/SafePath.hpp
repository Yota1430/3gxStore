#pragma once
#include <string>
#include <string_view>

namespace core
{
    enum class PathKind
    {
        Invalid,
        Plugin,
        Data,
    };

    constexpr size_t            kMaxRecordPath = 200;
    constexpr std::string_view  kAnyTitleId = "0000000000000000";
    constexpr std::string_view  kDefaultPlugin = "default.3gx";

    bool        isTitleId(std::string_view text);
    std::string normalizeTitleId(std::string_view text);

    PathKind    checkCatalogPath(std::string_view path);

    PathKind    checkInstalledPath(std::string_view path, std::string_view titleId);

    PathKind    checkRecordPath(std::string_view path, std::string_view titleId);

    bool        isSafeFileName(std::string_view name);

    std::string pathInside(std::string_view path, std::string_view folder);

    std::string resolveCatalogPath(std::string_view path, std::string_view titleId);

    bool        isAllowedUrl(std::string_view url, bool allowLocalHttp);

    bool        isSha256(std::string_view text);
}
