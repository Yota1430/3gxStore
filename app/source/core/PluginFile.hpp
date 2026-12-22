#pragma once
#include "core/FileSystem.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace core
{
    struct PluginFileName
    {
        std::string folder;
        std::string base;
        std::string extension;
        std::string suffix;

        bool        isDisabled() const { return !suffix.empty(); }
        std::string name() const { return base + extension + suffix; }
        std::string path() const { return folder + "/" + name(); }
    };

    bool        splitPluginPath(std::string_view path, PluginFileName &out);

    enum class NameError { None, Bad, TooLong };

    std::string typedBaseName(std::string_view typed);
    NameError   checkBaseName(std::string_view base);
    NameError   checkPluginPathLength(const PluginFileName &file, std::string_view pluginsFolder);

    enum class PluginPlace { Game, AnyGame, NotLoaded, Outside };

    PluginPlace placeOf(const PluginFileName &file, std::string_view pluginsFolder, std::string &titleId);

    struct FoundPlugin
    {
        std::string path;
        uint32_t    size = 0;
    };

    struct ScanResult
    {
        std::vector<FoundPlugin>    files;
        bool                        incomplete = false;
        bool                        cancelled = false;
    };

    struct ScanOptions
    {
        std::string                             root = "sdmc:";
        std::vector<std::string>                skipped;
        size_t                                  maxDepth = 24;
        size_t                                  maxFiles = 2000;
        size_t                                  maxPending = 8192;
        std::function<bool()>                   cancelled;
        std::function<void(size_t, size_t)>     progress;
    };

    ScanResult  scanPlugins(FileSystem &fs, const ScanOptions &options);
    void        refreshFolder(FileSystem &fs, const std::string &folder, ScanResult &result);
}
