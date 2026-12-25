#include "core/BatchUpdate.hpp"
#include "core/SafePath.hpp"
#include "core/Text.hpp"

#include <algorithm>

namespace core
{
    std::vector<BatchItem> listUpdates(const Catalog &catalog, const InstalledDb &db)
    {
        std::vector<BatchItem> items;

        for (const InstalledEntry &entry : db.entries)
            if (const Version *update = findUpdate(catalog, entry.id, entry.titleId, entry.version))
                items.push_back({ entry.id, entry.titleId, entry.name, entry.version, update->name, update->downloadSize });
        return items;
    }

    std::vector<KnownHash> listHashes(const Catalog &catalog, bool allowLocalHttp)
    {
        std::vector<KnownHash> hashes;

        for (size_t i = 0; i < catalog.plugins.size(); i++)
            for (size_t j = 0; j < catalog.plugins[i].versions.size(); j++)
            {
                VersionFiles files;

                if (loadVersion(catalog, catalog.plugins[i].versions[j], allowLocalHttp, files))
                    for (const CatalogFile &file : files.files)
                        if (file.isPlugin)
                            hashes.push_back({ file.sha256, file.size, static_cast<uint16_t>(i), static_cast<uint16_t>(j) });
            }
        std::stable_sort(hashes.begin(), hashes.end(), [](const KnownHash &a, const KnownHash &b) { return a.sha256 < b.sha256; });
        return hashes;
    }

    static std::vector<KnownHash>::const_iterator findHash(const std::vector<KnownHash> &hashes, const std::string &sha256)
    {
        return std::lower_bound(hashes.begin(), hashes.end(), sha256, [](const KnownHash &item, const std::string &value) { return item.sha256 < value; });
    }

    bool isListed(const std::vector<KnownHash> &hashes, const std::string &sha256)
    {
        const auto found = findHash(hashes, sha256);

        return found != hashes.end() && found->sha256 == sha256;
    }

    static bool isUpdatable(const std::string &path, const std::string &plugins, std::string &titleId)
    {
        PluginFileName name;

        if (!splitPluginPath(path, name))
            return false;

        const PluginPlace place = placeOf(name, plugins, titleId);

        return (place == PluginPlace::Game || place == PluginPlace::AnyGame) && checkRecordPath(pathInside(path, plugins), titleId) == PathKind::Plugin;
    }

    void identifyFiles(FileSystem &fs, const Catalog &catalog, const std::vector<KnownHash> &hashes, const std::string &plugins,
                       const std::vector<FoundPlugin> &files, const std::function<bool()> &cancelled, std::vector<KnownFile> &known)
    {
        std::vector<uint32_t>           sizes;
        std::vector<const FoundPlugin *> targets;
        uint32_t                        total = 0;

        for (const KnownHash &hash : hashes)
            sizes.push_back(hash.size);
        std::sort(sizes.begin(), sizes.end());
        for (const FoundPlugin &file : files)
        {
            std::string titleId;

            if (isUpdatable(file.path, plugins, titleId) && std::binary_search(sizes.begin(), sizes.end(), file.size))
            {
                targets.push_back(&file);
                total += file.size;
            }
        }
        if (targets.empty())
            return;
        fs.progress().begin(Str::CheckingVersions, Unit::Bytes, total);
        for (const FoundPlugin *file : targets)
        {
            KnownFile   item;
            uint32_t    size = 0;

            if (cancelled && cancelled())
                return;
            if (!fs.hash(file->path, item.sha256, size))
                continue;
            for (auto it = findHash(hashes, item.sha256); it != hashes.end() && it->sha256 == item.sha256; ++it)
                item.matches.push_back({ catalog.plugins[it->plugin].id, catalog.plugins[it->plugin].versions[it->version].name });
            if (item.matches.empty())
                continue;
            item.path = file->path;
            known.push_back(std::move(item));
        }
    }

    static bool hasFile(const std::vector<FoundPlugin> &files, const std::string &path)
    {
        return std::any_of(files.begin(), files.end(), [&](const FoundPlugin &file) { return foldCase(file.path) == foldCase(path); });
    }

    static bool isTakenByOther(const Installer &installer, const std::string &id, const std::string &titleId, const std::string &path, std::string &other)
    {
        const InstalledEntry    *entry = installer.find(id, titleId);
        const InstalledFile     *file = entry != nullptr ? entry->plugin() : nullptr;

        if (file == nullptr || foldCase(installer.layout().target(file->path)) == foldCase(path))
            return false;
        other = installer.layout().target(file->path);
        return true;
    }

    std::vector<BatchItem> listFileUpdates(const Catalog &catalog, const Installer &installer, const std::vector<FoundPlugin> &files, const std::vector<KnownFile> &known)
    {
        struct Candidate
        {
            BatchItem   item;
            bool        isDisabled, isLatest;
        };

        std::vector<Candidate>  found;
        std::vector<BatchItem>  items;

        for (const KnownFile &file : known)
        {
            const InstalledEntry    *owner = installer.ownerOf(file.path);
            const KnownFile::Match  *match = nullptr;
            const Version           *update = nullptr;
            PluginFileName          name;
            std::string             titleId, other;

            if (!hasFile(files, file.path) || !isUpdatable(file.path, installer.layout().plugins, titleId) || !splitPluginPath(file.path, name))
                continue;
            for (const KnownFile::Match &item : file.matches)
                if (owner != nullptr && item.id == owner->id)
                {
                    match = &item;
                    update = findUpdate(catalog, item.id, titleId, item.version);
                    break;
                }
            for (size_t i = 0; match == nullptr && i < file.matches.size(); i++)
                if (std::none_of(file.matches.begin(), file.matches.begin() + static_cast<std::ptrdiff_t>(i), [&](const KnownFile::Match &item) { return item.id == file.matches[i].id; })
                    && (update = findUpdate(catalog, file.matches[i].id, titleId, file.matches[i].version)) != nullptr)
                    match = &file.matches[i];
            if (match == nullptr)
                match = &file.matches.front();
            if (isTakenByOther(installer, match->id, titleId, file.path, other) && hasFile(files, other))
                update = nullptr;

            const Plugin *plugin = catalog.findPlugin(match->id);

            if (plugin != nullptr)
                found.push_back({ { match->id, titleId, plugin->name.en, match->version, update != nullptr ? update->name : std::string(),
                                    update != nullptr ? update->downloadSize : 0, file.path, file.sha256 }, name.isDisabled(), update == nullptr });
        }
        for (size_t i = 0; i < found.size(); i++)
        {
            bool isBest = !found[i].isLatest;

            for (size_t j = 0; j < found.size() && isBest; j++)
                if (i != j && found[i].item.id == found[j].item.id && found[i].item.titleId == found[j].item.titleId)
                    isBest = !found[j].isLatest && (found[i].isDisabled != found[j].isDisabled ? found[j].isDisabled : i < j);
            if (isBest)
                items.push_back(found[i].item);
        }
        return items;
    }

    static BatchStatus checkFile(FileSystem &fs, const Installer &installer, const BatchItem &item)
    {
        const EntryType type = fs.type(item.path);
        std::string     sha256, other;
        uint32_t        size = 0;

        if (type != EntryType::File)
            return type == EntryType::None ? BatchStatus::Missing : BatchStatus::Unreadable;
        if (isTakenByOther(installer, item.id, item.titleId, item.path, other) && fs.type(other) != EntryType::None)
            return BatchStatus::Changed;
        fs.size(item.path, size);
        fs.progress().begin(Str::CheckingSd, Unit::Bytes, size);
        if (!fs.hash(item.path, sha256, size))
            return BatchStatus::Unreadable;
        return sha256 == item.sha256 ? BatchStatus::Updated : BatchStatus::Changed;
    }

    static BatchStatus checkEntry(FileSystem &fs, const Installer &installer, const InstalledEntry &entry)
    {
        const InstalledFile *file = entry.plugin();
        std::string         sha256;
        uint32_t            size = 0;

        if (file == nullptr)
            return BatchStatus::Missing;

        const std::string path = installer.layout().target(file->path);

        switch (fs.type(path))
        {
            case EntryType::None:   return BatchStatus::Missing;
            case EntryType::File:   break;
            default:                return BatchStatus::Unreadable;
        }
        fs.size(path, size);
        fs.progress().begin(Str::CheckingSd, Unit::Bytes, size);
        if (!fs.hash(path, sha256, size))
            return BatchStatus::Unreadable;
        return sha256 == file->sha256 ? BatchStatus::Updated : BatchStatus::Changed;
    }

    static bool isMoved(const InstalledFile &file)
    {
        PluginFileName name;

        return !file.origin.empty() || (splitPluginPath("/" + file.path, name) && name.isDisabled());
    }

    static BatchResult updateOne(FileSystem &fs, Installer &installer, const Catalog &catalog, const BatchItem &item, const BatchTools &tools)
    {
        const InstalledEntry    *entry = installer.find(item.id, item.titleId);
        const Plugin            *plugin = catalog.findPlugin(item.id);
        const Game              *game = catalog.findGame(item.titleId);
        const bool              isFile = !item.path.empty();
        const Version           *version = isFile || entry != nullptr ? findUpdate(catalog, item.id, item.titleId, isFile ? item.current : entry->version) : nullptr;
        InstallPlan             plan;

        if (!isFile && entry == nullptr)
            return { BatchStatus::Missing, "", {} };
        if (version == nullptr || !Installer::makePlan(catalog, *plugin, *version, *game, tools.allowLocalHttp, plan)
            || (isFile && !Installer::aimAt(plan, pathInside(item.path, installer.layout().plugins), item.sha256)))
            return { BatchStatus::BadPlan, "", {} };
        if (const InstalledFile *file = isFile ? nullptr : entry->plugin())
            if (isMoved(*file) && !Installer::aimAt(plan, file->path, file->sha256))
                return { BatchStatus::BadPlan, "", {} };
        if (plan.oldFormat && !tools.canLoadOld)
            return { BatchStatus::NeedsLuma, "", {} };

        const BatchStatus state = isFile ? checkFile(fs, installer, item) : checkEntry(fs, installer, *entry);

        if (state != BatchStatus::Updated)
            return { state, "", {} };

        const Precheck precheck = installer.precheck(plan);

        if (!precheck.ok)
            return { BatchStatus::Unreadable, precheck.path, {} };
        if (precheck.replaces)
            return { BatchStatus::Changed, "", {} };
        if (!tools.hasSpace(plan.requiredSize))
            return { BatchStatus::NoSpace, "", {} };

        const FetchResult fetched = tools.fetch(plan);

        switch (fetched.status)
        {
            case FetchStatus::Ok:           break;
            case FetchStatus::Cancelled:    return { BatchStatus::NotDone, "", {} };
            case FetchStatus::Mismatch:     return { BatchStatus::BadFile, fetched.message, {} };
            case FetchStatus::Failed:       return { BatchStatus::DownloadFailed, fetched.message, {} };
        }

        InstallResult done = installer.install(plan, false, tools.cancelled);

        switch (done.status)
        {
            case InstallStatus::Ok:             return { BatchStatus::Updated, "", std::move(done.kept) };
            case InstallStatus::Cancelled:      return { BatchStatus::NotDone, "", {} };
            case InstallStatus::BadFile:        return { BatchStatus::BadFile, done.path, {} };
            case InstallStatus::NeedsConfirm:   return { BatchStatus::Changed, "", {} };
            case InstallStatus::Failed:         return { BatchStatus::Failed, done.path, {} };
            case InstallStatus::RollbackFailed: break;
        }
        return { BatchStatus::RollbackFailed, done.path, {} };
    }

    std::vector<BatchResult> updateAll(FileSystem &fs, Installer &installer, const Catalog &catalog, const std::vector<BatchItem> &items, const BatchTools &tools)
    {
        std::vector<BatchResult> results(items.size());

        for (size_t i = 0; i < items.size() && !tools.cancelled(); i++)
        {
            tools.started(i);
            installer.cleanTemp();
            results[i] = updateOne(fs, installer, catalog, items[i], tools);
            if (results[i].status == BatchStatus::RollbackFailed)
                break;
            installer.cleanTemp();
        }
        return results;
    }
}
