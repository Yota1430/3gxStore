#pragma once
#include "core/Catalog.hpp"
#include "core/FileSystem.hpp"

#include <functional>
#include <string>
#include <vector>

namespace core
{
    struct Layout
    {
        std::string plugins = "sdmc:/luma/plugins";
        std::string home = "sdmc:/3ds/3gxStore";

        std::string temp() const { return home + "/tmp"; }
        std::string installed() const { return home + "/installed.json"; }
        std::string journal() const { return temp() + "/journal.json"; }
        std::string target(const std::string &path) const { return plugins + "/" + path; }
        std::string folderOf(const std::string &titleId) const;
    };

    struct InstalledFile
    {
        std::string path;
        std::string sha256;
        bool        placed = false;
        bool        isPlugin = false;
        std::string origin = "";
    };

    struct InstalledEntry
    {
        std::string                 id, name, version, titleId, gameName;
        std::vector<InstalledFile>  files;

        const InstalledFile         *plugin() const;
    };

    struct InstalledDb
    {
        uint32_t                    transaction = 0;
        std::vector<InstalledEntry> entries;
        std::vector<std::string>    dirs;
    };

    struct PlanArchive
    {
        std::string url, sha256;
        std::string temp;
        uint32_t    size = 0;
    };

    struct PlanFile
    {
        std::string url, path, sha256;
        std::string member;
        int         archive = -1;
        std::string temp;
        uint32_t    size = 0;
        bool        isPlugin = false;
    };

    struct InstallPlan
    {
        std::string             id, name, version, titleId, gameName;
        std::vector<PlanArchive> archives;
        std::vector<PlanFile>   files;
        uint32_t                downloadSize = 0, requiredSize = 0;
        bool                    oldFormat = false;
        std::string             current, origin;
    };

    struct Precheck
    {
        bool                        ok = false;
        std::string                 path;
        bool                        replaces = false;
        std::string                 replacedName;
        std::string                 replacedId;
        std::vector<std::string>    others;
        std::string                 movedPath;
    };

    enum class InstallStatus
    {
        Ok,
        Cancelled,
        BadFile,
        NeedsConfirm,
        Failed,
        RollbackFailed,
    };

    struct InstallResult
    {
        InstallStatus               status = InstallStatus::Failed;
        std::string                 path;
        std::vector<std::string>    kept;
    };

    struct RemoveResult
    {
        bool                        ok = false;
        std::vector<std::string>    keptShared;
        std::vector<std::string>    keptChanged;
        std::vector<std::string>    failed;
    };

    enum class FileStatus
    {
        Ok,
        NotReady,
        Missing,
        Changed,
        Exists,
        BadName,
        TooLong,
        Failed,
        RollbackFailed,
    };

    struct FileResult
    {
        FileStatus  status = FileStatus::Failed;
        std::string path;
    };

    struct FileCheck
    {
        FileStatus                  status = FileStatus::Failed;
        std::string                 ownerId, ownerTitle;
        std::vector<std::string>    others;

        bool                        isOwned() const { return !ownerId.empty(); }
    };

    struct DeleteResult
    {
        FileStatus      status = FileStatus::Failed;
        bool            removedEntry = false;
        RemoveResult    removal;
    };

    enum class StartupStatus
    {
        Ok,
        RolledBack,
        RecordBroken,
        Failed,
    };

    class Installer
    {
    public:
        Installer(FileSystem &fs, Layout layout): _fs(fs), _layout(std::move(layout)) {}

        StartupStatus           start();

        const InstalledDb       &db() const { return _db; }
        const Layout            &layout() const { return _layout; }
        const InstalledEntry    *find(const std::string &id, const std::string &titleId) const;

        static bool             makePlan(const Catalog &catalog, const Plugin &plugin, const Version &version, const Game &game,
                                         bool allowLocalHttp, InstallPlan &out);

        static bool             aimAt(InstallPlan &plan, const std::string &path, const std::string &current);

        Precheck                precheck(const InstallPlan &plan);
        InstallResult           install(const InstallPlan &plan, bool allowReplace,
                                        const std::function<bool()> &cancelled = nullptr);
        RemoveResult            remove(const std::string &id, const std::string &titleId);

        const InstalledEntry    *ownerOf(const std::string &fullPath) const;
        FileCheck               checkFile(const std::string &fullPath, uint32_t size);
        FileResult              moveFile(const std::string &from, const std::string &to, uint32_t size);
        FileResult              chooseFile(const std::string &folder, const std::string &chosen);
        DeleteResult            deleteFile(const std::string &fullPath, uint32_t size, bool isOwned);

        bool                    cleanTemp();

        static std::string      dbToText(const InstalledDb &db);
        static bool             dbFromText(const std::string &text, InstalledDb &out);

    private:
        struct Operation
        {
            std::string path;
            std::string temp;
            std::string backup;
            std::string sha256;
            std::string restore;
        };
        struct Move
        {
            std::string from, to;
            std::string temp;
        };
        struct Journal
        {
            uint32_t                    transaction = 0;
            std::vector<Operation>      operations;
            std::vector<std::string>    newDirs;
            Move                        move;
        };

        std::string     tempPath(const std::string &name) const { return _layout.temp() + "/" + name; }
        bool            ensureDir(const std::string &path);
        uint32_t        sizeOf(const std::string &fullPath);
        uint32_t        precheckSize(const InstallPlan &plan, const std::string &pluginPath);
        uint32_t        installSize(const InstallPlan &plan);
        bool            dropFile(const std::string &path);
        bool            isSameItem(const InstallPlan &plan, const std::string &path, const std::string &sha256) const;
        const InstalledFile *findPlaced(const std::string &path) const;
        bool            writeJournal(const Journal &journal);
        bool            readJournal(Journal &journal);
        bool            rollBack(const Journal &journal);
        bool            undoMove(const Move &move);
        bool            findExact(const std::string &path, bool &found);
        std::string     exactPath(const std::string &path);
        FileStatus      checkPresent(const std::string &fullPath, uint32_t size);
        void            removeTrackedDirs(const std::string &path, std::vector<std::string> &dirs);
        bool            saveDb(const InstalledDb &db);
        StartupStatus   loadDb();

        FileSystem      &_fs;
        Layout          _layout;
        InstalledDb     _db;
        bool            _ready = false;
    };
}
