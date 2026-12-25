#include "core/Favorites.hpp"
#include "core/Json.hpp"
#include "core/Text.hpp"

#include <algorithm>

namespace core
{
    static constexpr size_t kMaxFavoritesSize = 64 * 1024, kMaxId = 64;

    bool isFavorite(const std::vector<std::string> &ids, const std::string &id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }

    bool loadFavorites(FileSystem &fs, const std::string &path, std::vector<std::string> &ids)
    {
        ids.clear();
        for (const std::string &candidate : { path, path + ".new" })
        {
            const EntryType type = fs.type(candidate);
            std::string     text, error;
            Json            json;

            if (type == EntryType::None)
                continue;
            if (type != EntryType::File || !fs.readText(candidate, text, kMaxFavoritesSize))
                return false;
            if (!Json::parse(text, json, error) || !json["ids"].isArray())
                continue;
            for (const Json &item : json["ids"].items())
            {
                const std::string id = cleanText(item.str(), kMaxId);

                if (!id.empty() && !isFavorite(ids, id) && ids.size() < kMaxFavorites)
                    ids.push_back(id);
            }
            return true;
        }
        return true;
    }

    bool saveFavorites(FileSystem &fs, const std::string &path, const std::vector<std::string> &ids)
    {
        const std::string   fresh = path + ".new";
        std::string         text = "{\"ids\":[";

        for (size_t i = 0; i < ids.size(); i++)
            text += (i == 0 ? "" : ",") + jsonQuote(ids[i]);
        if ((fs.type(fresh) != EntryType::None && !fs.remove(fresh)) || !fs.writeText(fresh, text + "]}\n"))
            return false;
        return (fs.type(path) == EntryType::None || fs.remove(path)) && fs.rename(fresh, path);
    }

    std::vector<RecentItem> favoritePlugins(const Catalog &catalog, const std::vector<std::string> &ids)
    {
        std::vector<RecentItem> items;

        for (const std::string &id : ids)
            if (const Plugin *plugin = catalog.findPlugin(id))
            {
                const size_t version = plugin->defaultVersion();

                items.push_back({ static_cast<size_t>(plugin - catalog.plugins.data()), version, plugin->dateOf(plugin->versions[version]) });
            }
        return items;
    }
}
