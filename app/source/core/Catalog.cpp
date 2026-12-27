#include "core/Catalog.hpp"
#include "core/CheatText.hpp"
#include "core/Json.hpp"
#include "core/SafePath.hpp"
#include "core/Text.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <tuple>

namespace core
{
    static constexpr size_t     kMaxFiles = 256;
    static constexpr size_t     kMaxArchives = 16;
    static constexpr size_t     kMaxVersions = 200;
    static constexpr size_t     kMaxGames = 10000;
    static constexpr uint32_t   kMaxFileSize = 64 * 1024 * 1024;
    static constexpr uint32_t   kMaxTotalSize = 256 * 1024 * 1024;

    const Plugin *Catalog::findPlugin(std::string_view id) const
    {
        for (const Plugin &plugin : plugins)
            if (plugin.id == id)
                return &plugin;
        return nullptr;
    }

    const Game *Catalog::findGame(std::string_view titleId) const
    {
        for (const Game &game : games)
            if (game.titleId == titleId)
                return &game;
        return nullptr;
    }

    std::string titleIdText(uint64_t id)
    {
        char buffer[17];

        std::snprintf(buffer, sizeof(buffer), "%08lX%08lX", static_cast<unsigned long>(id >> 32), static_cast<unsigned long>(id & 0xFFFFFFFFu));
        return buffer;
    }

    bool Plugin::supports(const Version &version, size_t game) const
    {
        const std::vector<uint16_t> &list = gamesOf(version);

        return std::find(list.begin(), list.end(), game) != list.end();
    }

    template <class Accept>
    static size_t pickVersion(const std::vector<Version> &versions, Accept accept)
    {
        size_t newest = versions.size();

        for (size_t i = 0; i < versions.size(); i++)
        {
            if (!accept(versions[i]))
                continue;
            if (!versions[i].prerelease)
                return i;
            newest = std::min(newest, i);
        }
        return newest < versions.size() ? newest : 0;
    }

    size_t Plugin::defaultVersion() const
    {
        return pickVersion(versions, [](const Version &) { return true; });
    }

    size_t Plugin::defaultVersion(size_t game) const
    {
        return pickVersion(versions, [&](const Version &version) { return supports(version, game); });
    }

    const Version *findUpdate(const Catalog &catalog, std::string_view pluginId, std::string_view titleId, std::string_view installed)
    {
        const Plugin    *plugin = catalog.findPlugin(pluginId);
        const Game      *game = catalog.findGame(titleId);

        if (plugin == nullptr || game == nullptr)
            return nullptr;

        const size_t gameIndex = static_cast<size_t>(game - catalog.games.data());
        const size_t latest = plugin->defaultVersion(gameIndex);

        if (!plugin->supports(plugin->versions[latest], gameIndex))
            return nullptr;
        for (size_t i = latest + 1; i < plugin->versions.size(); i++)
            if (plugin->versions[i].name == installed)
                return &plugin->versions[latest];
        return nullptr;
    }

    bool isDate(std::string_view text)
    {
        constexpr std::string_view  kShape = "0000-00-00";
        const auto                  number = [&](size_t at, size_t count)
        {
            int value = 0;

            for (size_t i = at; i < at + count; i++)
                value = value * 10 + (text[i] - '0');
            return value;
        };

        if (text.size() != kShape.size())
            return false;
        for (size_t i = 0; i < text.size(); i++)
            if (kShape[i] == '-' ? text[i] != '-' : text[i] < '0' || text[i] > '9')
                return false;
        return number(0, 4) >= 2000 && number(5, 2) >= 1 && number(5, 2) <= 12 && number(8, 2) >= 1 && number(8, 2) <= 31;
    }

    std::vector<RecentItem> recentPlugins(const Catalog &catalog, size_t limit)
    {
        std::vector<RecentItem> items;

        for (size_t i = 0; i < catalog.plugins.size(); i++)
        {
            const Plugin    &plugin = catalog.plugins[i];
            RecentItem      item { i, plugin.defaultVersion(), "" };

            for (size_t v = 0; v < plugin.versions.size(); v++)
                if (isDate(plugin.versions[v].date) && plugin.versions[v].date > item.date)
                {
                    item.version = v;
                    item.date = plugin.versions[v].date;
                }
            if (item.date.empty() && isDate(plugin.date))
                item.date = plugin.date;
            if (!item.date.empty())
                items.push_back(std::move(item));
        }
        std::stable_sort(items.begin(), items.end(), [](const RecentItem &a, const RecentItem &b) { return a.date > b.date; });
        if (items.size() > limit)
            items.resize(limit);
        return items;
    }

    static bool isMorePopular(const Plugin &a, const Plugin &b)
    {
        return std::tie(a.downloads, a.stars, a.date) > std::tie(b.downloads, b.stars, b.date);
    }

    std::vector<RecentItem> popularPlugins(const Catalog &catalog, size_t limit)
    {
        std::vector<RecentItem> items;

        for (size_t i = 0; i < catalog.plugins.size(); i++)
        {
            const Plugin    &plugin = catalog.plugins[i];
            const size_t    version = plugin.defaultVersion();

            if (plugin.downloads >= kShownDownloads)
                items.push_back({ i, version, plugin.dateOf(plugin.versions[version]) });
        }
        std::stable_sort(items.begin(), items.end(), [&](const RecentItem &a, const RecentItem &b) { return isMorePopular(catalog.plugins[a.plugin], catalog.plugins[b.plugin]); });
        if (items.size() > limit)
            items.resize(limit);
        return items;
    }

    static std::string makeSearchKey(const LocalText &name, const std::string &reading)
    {
        return foldForSearch(name.en) + "\n" + foldForSearch(reading) + (name.ja.empty() ? "" : "\n" + foldForSearch(name.ja));
    }

    static LocalText readText(const Json &json, const char *key, size_t maxChars, bool keepNewline = false)
    {
        LocalText text { cleanText(json[key].str(), maxChars, keepNewline), cleanText(json["ja"][key].str(), maxChars, keepNewline) };

        if (text.ja == text.en || foldForSearch(text.ja).empty())
            text.ja = std::string();
        return text;
    }

    static Icon readIcon(const Json &json, const std::string &name)
    {
        Icon                icon;
        const std::string   text = cleanText(json["text"].str(), 2);
        const std::string   &color = json["color"].str();

        icon.text = countChars(text) == 1 ? text : firstChar(name);
        if (color.size() == 7 && color[0] == '#' && color.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos)
            icon.color = static_cast<uint32_t>(std::strtoul(color.c_str() + 1, nullptr, 16));
        return icon;
    }

    static bool readGame(const std::string &titleId, const Json &json, Game &game)
    {
        if (!isTitleId(titleId) || !json.isObject())
            return false;
        game.titleId = normalizeTitleId(titleId);
        game.id = std::strtoull(titleId.c_str(), nullptr, 16);
        game.name = readText(json, "name", 80);
        if (foldForSearch(game.name.en).empty())
            return false;
        game.icon = readIcon(json["icon"], game.name.en);
        game.searchKey = makeSearchKey(game.name, json["reading"].str());
        return true;
    }

    static bool isPluginId(const std::string &id)
    {
        return !id.empty() && id.size() <= 64 && id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos;
    }

    static bool readHash(const Json &json, std::string &out)
    {
        out = toLowerAscii(json.str());
        return isSha256(out);
    }

    static bool readMember(const Json &item, std::string &out)
    {
        const std::string &text = item["member"].str();
        const std::string &hex = item["memberHex"].str();

        if (text.empty() == hex.empty() || text.size() > 1000 || hex.size() > 2000 || hex.size() % 2 != 0
            || hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
            return false;
        out = text;
        for (size_t i = 0; i < hex.size(); i += 2)
            out += static_cast<char>(std::strtoul(hex.substr(i, 2).c_str(), nullptr, 16));
        return true;
    }

    static bool addSize(uint32_t &total, uint32_t size)
    {
        if (size > kMaxFileSize || size > kMaxTotalSize - total)
            return false;
        total += size;
        return true;
    }

    static bool readFiles(const Json &json, bool allowLocalHttp, VersionFiles &out, uint32_t &downloadSize, uint32_t &requiredSize)
    {
        std::set<std::string>   seen;
        std::set<int>           used;
        size_t                  pluginCount = 0;
        uint32_t                extracted = 0;

        out = VersionFiles();
        downloadSize = requiredSize = 0;
        if (json["archives"].type() != Json::Type::Null && !json["archives"].isArray())
            return false;
        if (json["archives"].items().size() > kMaxArchives || json["files"].items().empty() || json["files"].items().size() > kMaxFiles)
            return false;

        for (const Json &item : json["archives"].items())
        {
            CatalogArchive archive;

            archive.url = item["url"].str();
            if (!isAllowedUrl(archive.url, allowLocalHttp) || !readHash(item["sha256"], archive.sha256) || !item["size"].toUint(archive.size)
                || archive.size == 0 || !addSize(downloadSize, archive.size))
                return false;
            out.archives.push_back(std::move(archive));
        }
        for (const Json &item : json["files"].items())
        {
            CatalogFile file;

            file.path = item["path"].str();
            file.url = item["url"].str();

            const PathKind  kind = checkCatalogPath(file.path);
            const bool      zipped = item["archive"].type() != Json::Type::Null;

            file.isPlugin = kind == PathKind::Plugin;
            if (kind == PathKind::Invalid || !readHash(item["sha256"], file.sha256) || !item["size"].toUint(file.size)
                || (file.isPlugin && file.size == 0))
                return false;
            if (!seen.insert(toLowerAscii(file.path)).second)
                return false;

            if (zipped)
            {
                uint32_t index = 0;

                if (item["url"].type() != Json::Type::Null || !item["archive"].toUint(index) || index >= out.archives.size()
                    || !readMember(item, file.member) || !addSize(extracted, file.size))
                    return false;
                file.archive = static_cast<int>(index);
                used.insert(file.archive);
            }
            else if (!isAllowedUrl(file.url, allowLocalHttp) || !addSize(downloadSize, file.size))
                return false;
            pluginCount += file.isPlugin ? 1 : 0;
            out.files.push_back(std::move(file));
        }
        requiredSize = downloadSize + extracted;
        return pluginCount == 1 && used.size() == out.archives.size();
    }

    static std::vector<uint16_t> readTitles(const Json &json, const Catalog &catalog)
    {
        std::vector<uint16_t> games;

        for (const Json &title : json.items())
        {
            const Game *game = isTitleId(title.str()) ? catalog.findGame(normalizeTitleId(title.str())) : nullptr;

            if (game == nullptr)
                continue;

            const uint16_t index = static_cast<uint16_t>(game - catalog.games.data());

            if (std::find(games.begin(), games.end(), index) == games.end())
                games.push_back(index);
        }
        return games;
    }

    static bool readVersion(const Json &json, bool allowLocalHttp, const Catalog &catalog, const Plugin &plugin, Version &version)
    {
        VersionFiles    files;
        uint32_t        format = 0;

        version.name = cleanText(json["version"].str(), 40);
        version.date = cleanText(json["date"].str(), 20);
        version.prerelease = json["prerelease"].boolean();
        version.begin = json.begin();
        version.end = json.end();
        if (!json.isObject() || foldForSearch(version.name).empty() || !json["format"].toUint(format) || format < 1 || format > 3)
            return false;
        version.format = static_cast<uint8_t>(format);
        for (const Version &other : plugin.versions)
            if (other.name == version.name)
                return false;
        if (json["titles"].type() != Json::Type::Null)
        {
            version.games = readTitles(json["titles"], catalog);
            if (version.games.empty())
                return false;
        }
        if (plugin.gamesOf(version).empty() || !readFiles(json, allowLocalHttp, files, version.downloadSize, version.requiredSize))
            return false;
        for (uint16_t game : plugin.gamesOf(version))
            if (catalog.games[game].isAny())
                for (const CatalogFile &file : files.files)
                    if (resolveCatalogPath(file.path, kAnyTitleId).empty())
                        return false;
        return true;
    }

    static uint32_t readCount(const Json &json)
    {
        uint32_t count = 0;

        return json.toUint(count) ? count : 0;
    }

    static bool readPlugin(const Json &json, bool allowLocalHttp, const Catalog &catalog, Plugin &plugin, size_t &skipped)
    {
        plugin.id = json["id"].str();
        plugin.name = readText(json, "name", 80);
        if (!isPluginId(plugin.id) || catalog.findPlugin(plugin.id) != nullptr || foldForSearch(plugin.name.en).empty())
            return false;

        plugin.author = readText(json, "author", 200);
        plugin.date = cleanText(json["date"].str(), 20);
        plugin.description = readText(json, "description", 2000, true);
        plugin.source = cleanText(json["source"].str(), 300);
        plugin.downloads = readCount(json["downloads"]);
        plugin.stars = readCount(json["stars"]);
        plugin.permission = readText(json, "permission", 500, true);
        plugin.caution = readText(json, "caution", 500, true);
        plugin.searchKey = makeSearchKey(plugin.name, json["reading"].str());
        plugin.baseGames = readTitles(json["titles"], catalog);

        const std::vector<Json> &versions = json["versions"].items();

        plugin.versions.reserve(std::min(versions.size(), kMaxVersions));
        for (const Json &item : versions)
        {
            Version version;

            if (plugin.versions.size() < kMaxVersions && readVersion(item, allowLocalHttp, catalog, plugin, version))
                plugin.versions.push_back(std::move(version));
            else
                skipped++;
        }
        for (const Version &version : plugin.versions)
            for (uint16_t game : plugin.gamesOf(version))
                if (std::find(plugin.games.begin(), plugin.games.end(), game) == plugin.games.end())
                    plugin.games.push_back(game);
        return !plugin.versions.empty();
    }

    static bool readCheat(const Json &json, bool allowLocalHttp, const Catalog &catalog, CheatEntry &cheat)
    {
        cheat.id = json["id"].str();
        cheat.name = readText(json, "name", 80);
        cheat.date = cleanText(json["date"].str(), 20);
        cheat.source = cleanText(json["source"].str(), 300);
        cheat.description = readText(json, "description", 1000, true);
        cheat.permission = readText(json, "permission", 500, true);
        cheat.url = json["url"].str();
        cheat.codes = readCount(json["codes"]);
        cheat.removed = readCount(json["removed"]);
        cheat.games = readTitles(json["titles"], catalog);
        for (uint16_t game : cheat.games)
            if (catalog.games[game].isAny())
                return false;
        return json.isObject() && isPluginId(cheat.id) && !foldForSearch(cheat.name.en).empty() && !cheat.games.empty() && cheat.codes != 0
            && isAllowedUrl(cheat.url, allowLocalHttp) && readHash(json["sha256"], cheat.sha256) && json["size"].toUint(cheat.size)
            && cheat.size != 0 && cheat.size <= kMaxCheatSize
            && std::none_of(catalog.cheats.begin(), catalog.cheats.end(), [&](const CheatEntry &other) { return other.id == cheat.id; });
    }

    static bool addPlugin(const Json &item, bool allowLocalHttp, Catalog &out)
    {
        Plugin plugin;

        if (!readPlugin(item, allowLocalHttp, out, plugin, out.skipped))
            return false;
        for (uint16_t game : plugin.games)
            out.games[game].plugins.push_back(out.plugins.size());
        out.plugins.push_back(std::move(plugin));
        return true;
    }

    static bool addCheat(const Json &item, bool allowLocalHttp, Catalog &out)
    {
        CheatEntry cheat;

        if (!readCheat(item, allowLocalHttp, out, cheat))
            return false;
        for (uint16_t game : cheat.games)
            out.games[game].cheats.push_back(out.cheats.size());
        out.cheats.push_back(std::move(cheat));
        return true;
    }

    using AddItem = bool (*)(const Json &, bool, Catalog &);

    static bool readItems(JsonReader &reader, bool allowLocalHttp, Catalog &out, Progress *progress, AddItem add)
    {
        if (!reader.open('['))
            return false;
        for (bool first = true; reader.nextItem(first);)
        {
            const size_t    start = reader.pos();
            Json            item;

            if (!reader.read(item))
            {
                if (!reader.tooMany())
                    return false;
                reader.restart(start);
                if (!reader.skip())
                    return false;
                out.skipped++;
            }
            else if (!add(item, allowLocalHttp, out))
                out.skipped++;
            if (progress != nullptr)
                progress->reach(static_cast<uint32_t>(reader.pos()));
        }
        return reader.ok();
    }

    static void readLuma(const Json &json, bool allowLocalHttp, LumaRelease &out)
    {
        LumaRelease release;

        release.version = json["version"].str();
        release.date = cleanText(json["date"].str(), 20);
        release.url = json["url"].str();
        if (isForkRelease(release.version) && isFirmUrl(release.url, allowLocalHttp) && readHash(json["sha256"], release.sha256)
            && json["size"].toUint(release.size) && release.size >= kMinFirmSize && release.size <= kMaxFirmSize)
            out = std::move(release);
    }

    static AppPackage readPackage(const Json &json, bool allowLocalHttp)
    {
        AppPackage package;

        package.url = json["url"].str();
        return isAllowedUrl(package.url, allowLocalHttp) && readHash(json["sha256"], package.sha256) && json["size"].toUint(package.size)
            && package.size != 0 && package.size <= kMaxFileSize ? package : AppPackage();
    }

    bool parseApp(const std::string &text, bool allowLocalHttp, AppRelease &out)
    {
        AppRelease  release;
        AppVersion  version;
        std::string error;
        Json        json;

        out = AppRelease();
        if (!Json::parse(text, json, error) || !json.isObject())
            return false;
        if (json["version"].type() == Json::Type::Null && json["files"].type() == Json::Type::Null)
            return true;
        release.version = json["version"].str();
        release.date = cleanText(json["date"].str(), 20);
        release.homebrew = readPackage(json["files"]["3dsx"], allowLocalHttp);
        release.title = readPackage(json["files"]["cia"], allowLocalHttp);
        if (!parseAppVersion(release.version, version) || (!release.homebrew.isValid() && !release.title.isValid()))
            return false;
        out = std::move(release);
        return true;
    }

    static bool readOptional(JsonReader &reader, Json &value)
    {
        const size_t start = reader.pos();

        if (reader.read(value))
            return true;
        if (!reader.tooMany())
            return false;
        value = Json();
        reader.restart(start);
        return reader.skip();
    }

    CatalogError parseCatalog(std::string text, bool allowLocalHttp, Catalog &out, Progress *progress)
    {
        std::string key;
        size_t      skippedGames = 0;
        size_t      pluginsAt = 0;
        bool        hasSchema = false, hasGames = false, hasPlugins = false, hasCautious = false, hasCheats = false, hasLuma = false;

        const auto fail = [&out](CatalogError error)
        {
            out = Catalog();
            return error;
        };

        out = Catalog();
        if (text.size() > kMaxCatalogSize)
            return CatalogError::BadJson;
        out.text = std::move(text);
        if (progress != nullptr)
            progress->begin(Str::OpeningCatalog, Unit::Bytes, static_cast<uint32_t>(out.text.size()));

        JsonReader reader(out.text);

        if (!reader.open('{'))
            return fail(CatalogError::BadJson);
        for (bool first = true; reader.nextMember(first, key);)
        {
            Json value;

            if (key == "schema" && !hasSchema)
            {
                uint32_t schema = 0;

                if (!reader.read(value))
                    return fail(CatalogError::BadJson);
                if (!value.toUint(schema) || schema != 2)
                    return fail(CatalogError::BadSchema);
                hasSchema = true;
            }
            else if (key == "games" && !hasGames)
            {
                if (!reader.read(value) || !value.isObject() || value.members().size() > kMaxGames)
                    return fail(CatalogError::BadJson);
                for (const auto &member : value.members())
                {
                    Game game;

                    if (readGame(member.first, member.second, game) && out.findGame(game.titleId) == nullptr)
                        out.games.push_back(std::move(game));
                    else
                        out.skipped++;
                }
                hasGames = true;
                skippedGames = out.skipped;
            }
            else if (key == "plugins" && !hasPlugins)
            {
                hasPlugins = true;
                if (hasSchema && hasGames)
                {
                    if (!readItems(reader, allowLocalHttp, out, progress, addPlugin))
                        return fail(CatalogError::BadJson);
                    continue;
                }
                pluginsAt = reader.pos();
                if (!reader.skip())
                    return fail(CatalogError::BadJson);
            }
            else if (key == "cautious" && !hasCautious && hasSchema && hasGames)
            {
                hasCautious = true;
                if (!readItems(reader, allowLocalHttp, out, progress, addPlugin))
                    return fail(CatalogError::BadJson);
            }
            else if (key == "texts" && !hasCheats && hasSchema && hasGames)
            {
                hasCheats = true;
                if (!readItems(reader, allowLocalHttp, out, progress, addCheat))
                    return fail(CatalogError::BadJson);
            }
            else if (key == "luma" && !hasLuma)
            {
                hasLuma = true;
                if (!readOptional(reader, value))
                    return fail(CatalogError::BadJson);
                readLuma(value, allowLocalHttp, out.luma);
            }
            else if (!reader.skip())
                return fail(CatalogError::BadJson);
        }
        if (!reader.ok() || !reader.atEnd())
            return fail(CatalogError::BadJson);
        if (!hasSchema)
            return fail(CatalogError::BadSchema);
        if (!hasGames || !hasPlugins)
            return fail(CatalogError::BadJson);
        if (pluginsAt != 0)
        {
            reader.restart(pluginsAt);
            if (!readItems(reader, allowLocalHttp, out, progress, addPlugin))
                return fail(CatalogError::BadJson);
        }
        for (Game &game : out.games)
            std::stable_sort(game.plugins.begin(), game.plugins.end(), [&out](size_t a, size_t b) { return isMorePopular(out.plugins[a], out.plugins[b]); });
        for (Game &game : out.games)
            std::stable_sort(game.cheats.begin(), game.cheats.end(), [&out](size_t a, size_t b) { return out.cheats[a].date > out.cheats[b].date; });
        return out.plugins.empty() && out.skipped != skippedGames ? fail(CatalogError::Empty) : CatalogError::None;
    }

    bool loadVersion(const Catalog &catalog, const Version &version, bool allowLocalHttp, VersionFiles &out)
    {
        Json        json;
        std::string error;
        uint32_t    downloadSize, requiredSize;

        out = VersionFiles();
        return version.begin < version.end && version.end <= catalog.text.size()
            && Json::parse(std::string_view(catalog.text).substr(version.begin, version.end - version.begin), json, error)
            && readFiles(json, allowLocalHttp, out, downloadSize, requiredSize);
    }

    std::vector<size_t> searchGames(const Catalog &catalog, std::string_view query)
    {
        const std::string   needle = foldForSearch(query);
        std::vector<size_t> found;

        for (size_t i = 0; i < catalog.games.size(); i++)
            if ((!catalog.games[i].plugins.empty() || !catalog.games[i].cheats.empty()) && matchesFolded(catalog.games[i].searchKey, needle))
                found.push_back(i);
        return found;
    }

    std::vector<size_t> searchPlugins(const Catalog &catalog, std::string_view query)
    {
        const std::string   needle = foldForSearch(query);
        std::vector<size_t> found;

        for (size_t i = 0; i < catalog.plugins.size(); i++)
            if (matchesFolded(catalog.plugins[i].searchKey, needle))
                found.push_back(i);
        return found;
    }
}
