#include "core/PluginFile.hpp"
#include "core/SafePath.hpp"
#include "core/Text.hpp"

#include <algorithm>

namespace core
{
    static constexpr std::string_view   kExtension = ".3gx", kSuffix = ".bk";
    static constexpr size_t             kMaxFullPath = 240;
    static constexpr size_t             kMaxFolderPath = 700;

    static bool endsWith(std::string_view text, std::string_view lowerEnd)
    {
        return text.size() >= lowerEnd.size() && toLowerAscii(text.substr(text.size() - lowerEnd.size())) == lowerEnd;
    }

    bool splitPluginPath(std::string_view path, PluginFileName &out)
    {
        const size_t slash = path.rfind('/');

        out = PluginFileName();
        if (slash == std::string_view::npos)
            return false;

        std::string_view name = path.substr(slash + 1);

        if (endsWith(name, kSuffix))
        {
            out.suffix = name.substr(name.size() - kSuffix.size());
            name.remove_suffix(kSuffix.size());
        }
        if (!endsWith(name, kExtension) || name.size() == kExtension.size())
            return false;
        out.folder = path.substr(0, slash);
        out.extension = name.substr(name.size() - kExtension.size());
        out.base = name.substr(0, name.size() - kExtension.size());
        return true;
    }

    std::string typedBaseName(std::string_view typed)
    {
        PluginFileName      file;
        const std::string   path = "/" + std::string(typed);

        return splitPluginPath(path, file) && file.folder.empty() ? file.base : std::string(typed);
    }

    static size_t utf16Length(std::string_view text)
    {
        size_t      count = 0;
        char32_t    c;

        for (size_t pos = 0; pos < text.size();)
            if (decodeUtf8(text, pos, c))
                count += c >= 0x10000 ? 2 : 1;
        return count;
    }

    NameError checkBaseName(std::string_view base)
    {
        static constexpr std::string_view   kWideSpace = "\u3000";
        const std::string                   stem = toLowerAscii(base.substr(0, base.find('.')));

        if (!isSafeFileName(base) || !isValidUtf8(base) || cleanText(base, base.size()) != base)
            return NameError::Bad;
        if (base.front() == '.' || base.front() == ' ' || base.substr(0, kWideSpace.size()) == kWideSpace
            || (base.size() >= kWideSpace.size() && base.substr(base.size() - kWideSpace.size()) == kWideSpace))
            return NameError::Bad;
        for (std::string_view device : { "con", "prn", "aux", "nul" })
            if (stem == device)
                return NameError::Bad;
        if (stem.size() == 4 && (stem.compare(0, 3, "com") == 0 || stem.compare(0, 3, "lpt") == 0) && stem[3] >= '0' && stem[3] <= '9')
            return NameError::Bad;
        return utf16Length(base) > 200 ? NameError::TooLong : NameError::None;
    }

    NameError checkPluginPathLength(const PluginFileName &file, std::string_view pluginsFolder)
    {
        const std::string   path = file.folder + "/" + file.base + file.extension + std::string(kSuffix);
        const std::string   relative = pathInside(path, pluginsFolder);

        return utf16Length(path) > kMaxFullPath || relative.size() > kMaxRecordPath ? NameError::TooLong : NameError::None;
    }

    PluginPlace placeOf(const PluginFileName &file, std::string_view pluginsFolder, std::string &titleId)
    {
        titleId.clear();
        if (foldCase(file.folder) == foldCase(pluginsFolder))
        {
            if (toLowerAscii(file.base + file.extension) != kDefaultPlugin)
                return PluginPlace::NotLoaded;
            titleId = kAnyTitleId;
            return PluginPlace::AnyGame;
        }

        const std::string relative = pathInside(file.folder, pluginsFolder);

        if (relative.empty())
            return PluginPlace::Outside;
        if (!isTitleId(relative) || relative == kAnyTitleId)
            return PluginPlace::NotLoaded;
        titleId = normalizeTitleId(relative);
        return PluginPlace::Game;
    }

    static void sortFiles(std::vector<FoundPlugin> &files)
    {
        std::vector<std::pair<std::string, size_t>> order;
        std::vector<FoundPlugin>                    sorted;

        order.reserve(files.size());
        for (size_t i = 0; i < files.size(); i++)
            order.emplace_back(foldCase(files[i].path), i);
        std::sort(order.begin(), order.end());
        sorted.reserve(files.size());
        for (const auto &item : order)
            sorted.push_back(std::move(files[item.second]));
        files = std::move(sorted);
    }

    static void addFile(FileSystem &fs, const std::string &path, size_t maxFiles, ScanResult &result)
    {
        PluginFileName  file;
        uint32_t        size = 0;

        if (!splitPluginPath(path, file))
            return;
        if (result.files.size() >= maxFiles || !isValidUtf8(path) || !fs.size(path, size))
            result.incomplete = true;
        else
            result.files.push_back({ path, size });
    }

    ScanResult scanPlugins(FileSystem &fs, const ScanOptions &options)
    {
        struct Folder
        {
            std::string path;
            size_t      depth;
        };

        ScanResult                  result;
        std::vector<Folder>         pending = { { options.root, 0 } };
        std::vector<std::string>    skipped = { foldCase(options.root + "/Nintendo 3DS") };
        size_t                      folders = 0;

        for (const std::string &path : options.skipped)
            skipped.push_back(foldCase(path));

        while (!pending.empty() && !result.cancelled)
        {
            const Folder folder = std::move(pending.back());

            pending.pop_back();
            folders++;

            const bool read = fs.walk(folder.path, [&](const std::string &name, bool isDirectory)
            {
                const std::string path = folder.path + "/" + name;

                if (options.cancelled && options.cancelled())
                {
                    result.cancelled = true;
                    return false;
                }
                if (!isDirectory)
                    addFile(fs, path, options.maxFiles, result);
                else if (std::find(skipped.begin(), skipped.end(), foldCase(path)) == skipped.end())
                {
                    if (folder.depth + 1 > options.maxDepth || pending.size() >= options.maxPending || path.size() > kMaxFolderPath)
                        result.incomplete = true;
                    else
                        pending.push_back({ path, folder.depth + 1 });
                }
                return true;
            });

            if (!read)
                result.incomplete = true;
            if (options.cancelled && options.cancelled())
                result.cancelled = true;
            if (options.progress)
                options.progress(folders, result.files.size());
        }
        sortFiles(result.files);
        return result;
    }

    void refreshFolder(FileSystem &fs, const std::string &folder, ScanResult &result)
    {
        ScanResult          fresh;
        const std::string   key = foldCase(folder);
        const EntryType     type = fs.type(folder);

        if (type != EntryType::None && (type != EntryType::Directory || !fs.walk(folder, [&](const std::string &name, bool isDirectory)
            {
                if (!isDirectory)
                    addFile(fs, folder + "/" + name, 2000, fresh);
                return true;
            })))
        {
            result.incomplete = true;
            return;
        }
        result.incomplete = result.incomplete || fresh.incomplete;
        result.files.erase(std::remove_if(result.files.begin(), result.files.end(),
                                          [&](const FoundPlugin &file) { return foldCase(file.path.substr(0, file.path.rfind('/'))) == key; }),
                           result.files.end());
        for (FoundPlugin &file : fresh.files)
            result.files.push_back(std::move(file));
        sortFiles(result.files);
    }
}
