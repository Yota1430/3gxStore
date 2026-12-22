#include "core/BatchUpdate.hpp"
#include "core/PluginFile.hpp"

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

    static BatchStatus checkEntry(FileSystem &fs, const Installer &installer, const InstalledEntry &entry)
    {
        const InstalledFile *file = entry.plugin();
        PluginFileName      name;
        std::string         sha256;
        uint32_t            size = 0;

        if (file == nullptr)
            return BatchStatus::Missing;
        if (!file->origin.empty() || (splitPluginPath("/" + file->path, name) && name.isDisabled()))
            return BatchStatus::Moved;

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

    static BatchResult updateOne(FileSystem &fs, Installer &installer, const Catalog &catalog, const BatchItem &item, const BatchTools &tools)
    {
        const InstalledEntry    *entry = installer.find(item.id, item.titleId);
        const Plugin            *plugin = catalog.findPlugin(item.id);
        const Game              *game = catalog.findGame(item.titleId);
        const Version           *version = entry != nullptr ? findUpdate(catalog, item.id, item.titleId, entry->version) : nullptr;
        InstallPlan             plan;

        if (entry == nullptr)
            return { BatchStatus::Missing, "", {} };
        if (version == nullptr || !Installer::makePlan(catalog, *plugin, *version, *game, tools.allowLocalHttp, plan))
            return { BatchStatus::BadPlan, "", {} };
        if (plan.oldFormat && !tools.canLoadOld)
            return { BatchStatus::NeedsLuma, "", {} };

        const BatchStatus state = checkEntry(fs, installer, *entry);

        if (state != BatchStatus::Updated)
            return { state, "", {} };

        const Precheck precheck = installer.precheck(plan);

        if (!precheck.ok)
            return { BatchStatus::Unreadable, precheck.path, {} };
        if (precheck.replaces)
            return { BatchStatus::Changed, "", {} };
        if (!precheck.movedPath.empty())
            return { BatchStatus::Moved, "", {} };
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
