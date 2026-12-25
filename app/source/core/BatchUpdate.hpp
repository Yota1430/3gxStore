#pragma once
#include "core/Catalog.hpp"
#include "core/Installer.hpp"
#include "core/PluginFile.hpp"

#include <functional>
#include <string>
#include <vector>

namespace core
{
    struct BatchItem
    {
        std::string id, titleId, name, current, next;
        uint32_t    downloadSize = 0;
        std::string path = "", sha256 = "";
    };

    struct KnownHash
    {
        std::string sha256;
        uint32_t    size = 0;
        uint16_t    plugin = 0, version = 0;
    };

    struct KnownFile
    {
        struct Match
        {
            std::string id, version;
        };

        std::string         path, sha256;
        std::vector<Match>  matches;
    };

    enum class BatchStatus
    {
        NotDone,
        Updated,
        Changed,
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
    std::vector<KnownHash>      listHashes(const Catalog &catalog, bool allowLocalHttp);
    bool                        isListed(const std::vector<KnownHash> &hashes, const std::string &sha256);
    void                        identifyFiles(FileSystem &fs, const Catalog &catalog, const std::vector<KnownHash> &hashes, const std::string &plugins,
                                              const std::vector<FoundPlugin> &files, const std::function<bool()> &cancelled, std::vector<KnownFile> &known);
    std::vector<BatchItem>      listFileUpdates(const Catalog &catalog, const Installer &installer, const std::vector<FoundPlugin> &files, const std::vector<KnownFile> &known);
    std::vector<BatchResult>    updateAll(FileSystem &fs, Installer &installer, const Catalog &catalog, const std::vector<BatchItem> &items, const BatchTools &tools);
}
