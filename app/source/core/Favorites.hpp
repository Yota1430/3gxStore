#pragma once
#include "core/Catalog.hpp"
#include "core/FileSystem.hpp"

#include <string>
#include <vector>

namespace core
{
    constexpr size_t kMaxFavorites = 300;

    bool                    loadFavorites(FileSystem &fs, const std::string &path, std::vector<std::string> &ids);
    bool                    saveFavorites(FileSystem &fs, const std::string &path, const std::vector<std::string> &ids);
    bool                    isFavorite(const std::vector<std::string> &ids, const std::string &id);
    std::vector<RecentItem> favoritePlugins(const Catalog &catalog, const std::vector<std::string> &ids);
}
