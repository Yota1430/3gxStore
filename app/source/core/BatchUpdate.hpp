#pragma once
#include "core/Catalog.hpp"
#include "core/Installer.hpp"

#include <functional>
#include <string>
#include <vector>

namespace core
{
    struct BatchItem
    {
        std::string id, titleId, name, current, next;
        uint32_t    downloadSize = 0;
    };

    enum class BatchStatus
    {
        NotDone,
        Updated,
        Changed,
        Moved,
        Missing,
        NeedsLuma,
        Unreadable,
        BadPlan,
        NoSpace,
        DownloadFailed,
        BadFile,
        Failed,
        RollbackFailed,
    };

    struct BatchResult
    {
        BatchStatus                 status = BatchStatus::NotDone;
        std::string                 message;
        std::vector<std::string>    kept;

        bool                        isSkipped() const { return status >= BatchStatus::Changed && status <= BatchStatus::NeedsLuma; }
        bool                        isFailed() const { return status >= BatchStatus::Unreadable; }
    };

    enum class FetchStatus { Ok, Cancelled, Mismatch, Failed };

    struct FetchResult
    {
        FetchStatus status = FetchStatus::Failed;
        std::string message;
    };

    struct BatchTools
    {
        std::function<void(size_t)>                         started;
        std::function<bool(uint32_t)>                       hasSpace;
        std::function<FetchResult(const InstallPlan &)>     fetch;
        std::function<bool()>                               cancelled;
        bool                                                canLoadOld = false;
        bool                                                allowLocalHttp = false;
    };

    std::vector<BatchItem>      listUpdates(const Catalog &catalog, const InstalledDb &db);
    std::vector<BatchResult>    updateAll(FileSystem &fs, Installer &installer, const Catalog &catalog, const std::vector<BatchItem> &items, const BatchTools &tools);
}
