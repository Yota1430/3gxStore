#pragma once
#include "core/Firmware.hpp"
#include "core/Progress.hpp"
#include "core/SelfUpdate.hpp"
#include "core/Strings.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace core
{
    struct Icon
    {
        std::string text;
        uint32_t    color = 0x6D7A77;
    };

    struct LocalText
    {
        std::string en, ja;

        const std::string &get(Language language) const { return language == Language::Japanese && !ja.empty() ? ja : en; }
        const std::string &shown() const { return get(core::language()); }
    };

    struct Game
    {
        std::string         titleId;
        uint64_t            id = 0;
        LocalText           name;
        Icon                icon;
        std::string         searchKey;
        std::vector<size_t> plugins, cheats;

        bool                isAny() const { return id == 0; }
    };

    struct CatalogArchive
    {
        std::string url, sha256;
        uint32_t    size = 0;
    };

    struct CatalogFile
    {
        std::string path;
        std::string sha256;
        std::string url;
        std::string member;
        int         archive = -1;
        uint32_t    size = 0;
        bool        isPlugin = false;
    };

    struct VersionFiles
    {
        std::vector<CatalogArchive> archives;
        std::vector<CatalogFile>    files;
    };

    struct Version
    {
        std::string             name, date;
        std::vector<uint16_t>   games;
        uint32_t                downloadSize = 0;
        uint32_t                requiredSize = 0;
        uint32_t                begin = 0, end = 0;
        uint8_t                 format = 0;
        bool                    prerelease = false;

        bool                    isOldFormat() const { return format == 1; }
    };

    constexpr uint32_t kPopularDownloads = 1000, kShownDownloads = 100;

    struct Plugin
    {
        std::string             id, date, source;
        LocalText               name, author, description, permission, caution;
        std::string             searchKey;
        std::vector<uint16_t>   baseGames;
        std::vector<uint16_t>   games;
        std::vector<Version>    versions;
        uint32_t                downloads = 0, stars = 0;

        bool                    isCautious() const { return !caution.en.empty(); }
        bool                    isPopular() const { return downloads >= kPopularDownloads; }
        const std::string       &dateOf(const Version &version) const { return version.date.empty() ? date : version.date; }
        const std::vector<uint16_t> &gamesOf(const Version &version) const { return version.games.empty() ? baseGames : version.games; }
        bool                    supports(const Version &version, size_t game) const;
        size_t                  defaultVersion() const;
        size_t                  defaultVersion(size_t game) const;
    };

    struct CheatEntry
    {
        std::string             id, date, source, url, sha256;
        LocalText               name, description, permission;
        std::vector<uint16_t>   games;
        uint32_t                size = 0, codes = 0, removed = 0;
    };

    struct Catalog
    {
        std::string         text;
        std::vector<Game>   games;
        std::vector<Plugin> plugins;
        std::vector<CheatEntry> cheats;
        LumaRelease         luma;
        size_t              skipped = 0;

        const Plugin        *findPlugin(std::string_view id) const;
        const Game          *findGame(std::string_view titleId) const;
    };

    enum class CatalogError { None, BadJson, BadSchema, Empty };

    constexpr size_t kMaxCatalogSize = 4 * 1024 * 1024;

    constexpr size_t kMaxAppInfoSize = 16 * 1024;

    bool            parseApp(const std::string &text, bool allowLocalHttp, AppRelease &out);
    CatalogError    parseCatalog(std::string text, bool allowLocalHttp, Catalog &out, Progress *progress = nullptr);

    bool            loadVersion(const Catalog &catalog, const Version &version, bool allowLocalHttp, VersionFiles &out);

    const Version   *findUpdate(const Catalog &catalog, std::string_view pluginId, std::string_view titleId, std::string_view installed);

    struct RecentItem
    {
        size_t      plugin = 0, version = 0;
        std::string date;
    };

    constexpr size_t kRecentLimit = 50;

    bool                    isDate(std::string_view text);
    std::vector<RecentItem> recentPlugins(const Catalog &catalog, size_t limit = kRecentLimit);
    std::vector<RecentItem> popularPlugins(const Catalog &catalog, size_t limit = kRecentLimit);

    std::string     titleIdText(uint64_t id);

    std::vector<size_t> searchGames(const Catalog &catalog, std::string_view query);
    std::vector<size_t> searchPlugins(const Catalog &catalog, std::string_view query);
}
