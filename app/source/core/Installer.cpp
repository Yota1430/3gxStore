#include "core/Installer.hpp"
#include "core/Json.hpp"
#include "core/PluginFile.hpp"
#include "core/SafePath.hpp"
#include "core/Text.hpp"

#include <algorithm>
#include <set>

namespace core
{
    static constexpr size_t kMaxRecordSize = 2 * 1024 * 1024;

    static bool samePath(const std::string &a, const std::string &b)
    {
        return foldCase(a) == foldCase(b);
    }

    static std::string parentOf(const std::string &path)
    {
        const size_t slash = path.rfind('/');

        return slash == std::string::npos ? std::string() : path.substr(0, slash);
    }

    std::string Layout::folderOf(const std::string &titleId) const
    {
        return titleId == kAnyTitleId ? plugins : target(titleId);
    }

    const InstalledFile *InstalledEntry::plugin() const
    {
        for (const InstalledFile &file : files)
            if (file.isPlugin && file.placed)
                return &file;
        return nullptr;
    }

    static bool isInstalledPath(const std::string &path)
    {
        return checkRecordPath(path, path.substr(0, 16)) != PathKind::Invalid || checkRecordPath(path, kAnyTitleId) != PathKind::Invalid;
    }

    static bool isInstalledDir(const std::string &path)
    {
        return isInstalledPath(path + (isTitleId(path) ? "/a.3gx" : "/a.txt"));
    }

    static bool hasPath(const std::vector<std::string> &paths, const std::string &path)
    {
        return std::any_of(paths.begin(), paths.end(), [&](const std::string &item) { return samePath(item, path); });
    }

    static void addParents(const std::string &path, std::vector<std::string> &dirs)
    {
        for (std::string dir = parentOf(path); !dir.empty(); dir = parentOf(dir))
            if (!hasPath(dirs, dir))
                dirs.push_back(dir);
    }

    static bool isPluginMove(const std::string &from, const std::string &to)
    {
        PluginFileName a, b;

        if (!isValidUtf8(from) || !isValidUtf8(to) || !splitPluginPath(from, a) || !splitPluginPath(to, b) || a.folder != b.folder || from == to
            || from.compare(0, 6, "sdmc:/") != 0)
            return false;
        return (a.folder + "/").find("/../") == std::string::npos && (a.folder + "/").find("/./") == std::string::npos;
    }

    static bool isTempName(const std::string &name)
    {
        return !name.empty() && name.size() <= 32 && name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.") == std::string::npos
            && name[0] != '.' && name.back() != '.';
    }

    std::string Installer::dbToText(const InstalledDb &db)
    {
        std::string out = "{\"schema\":1,\"transaction\":" + std::to_string(db.transaction) + ",\"entries\":[";

        for (size_t i = 0; i < db.entries.size(); i++)
        {
            const InstalledEntry &entry = db.entries[i];

            out += i == 0 ? "\n" : ",\n";
            out += "{\"id\":" + jsonQuote(entry.id) + ",\"name\":" + jsonQuote(entry.name) + ",\"version\":" + jsonQuote(entry.version)
                 + ",\"title\":" + jsonQuote(entry.titleId) + ",\"game\":" + jsonQuote(entry.gameName) + ",\"files\":[";
            for (size_t j = 0; j < entry.files.size(); j++)
            {
                const InstalledFile &file = entry.files[j];

                out += j == 0 ? "\n " : ",\n ";
                out += "{\"path\":" + jsonQuote(file.path) + ",\"sha256\":" + jsonQuote(file.sha256)
                     + ",\"placed\":" + (file.placed ? "true" : "false");
                if (!file.origin.empty())
                    out += ",\"origin\":" + jsonQuote(file.origin);
                out += "}";
            }
            out += "]}";
        }
        out += "\n],\"dirs\":[";
        for (size_t i = 0; i < db.dirs.size(); i++)
            out += (i == 0 ? "" : ",") + jsonQuote(db.dirs[i]);
        return out + "]}\n";
    }

    bool Installer::dbFromText(const std::string &text, InstalledDb &out)
    {
        Json        root;
        std::string error;
        uint32_t    schema = 0;

        out = InstalledDb();
        if (!Json::parse(text, root, error) || !root["schema"].toUint(schema) || schema != 1
            || !root["transaction"].toUint(out.transaction) || !root["entries"].isArray())
            return false;

        for (const Json &item : root["entries"].items())
        {
            InstalledEntry entry;

            entry.id = cleanText(item["id"].str(), 64);
            entry.name = cleanText(item["name"].str(), 80);
            entry.version = cleanText(item["version"].str(), 40);
            entry.gameName = cleanText(item["game"].str(), 80);
            entry.titleId = normalizeTitleId(item["title"].str());
            if (entry.id.empty() || !isTitleId(entry.titleId))
                continue;
            for (const Json &fileItem : item["files"].items())
            {
                InstalledFile   file;

                file.path = fileItem["path"].str();
                file.sha256 = fileItem["sha256"].str();
                file.placed = fileItem["placed"].boolean();

                const PathKind      kind = checkRecordPath(file.path, entry.titleId);
                const std::string   &origin = fileItem["origin"].str();

                if (kind == PathKind::Invalid || !isSha256(file.sha256))
                    continue;
                file.isPlugin = kind == PathKind::Plugin;
                if (file.isPlugin && checkRecordPath(origin, entry.titleId) == PathKind::Plugin)
                    file.origin = origin;
                if (file.placed && !root["dirs"].isArray())
                    addParents(file.path, out.dirs);
                entry.files.push_back(std::move(file));
            }
            out.entries.push_back(std::move(entry));
        }
        for (const Json &item : root["dirs"].items())
            if (isInstalledDir(item.str()) && !hasPath(out.dirs, item.str()))
                out.dirs.push_back(item.str());
        return true;
    }

    bool Installer::dropFile(const std::string &path)
    {
        const EntryType type = _fs.type(path);

        return type == EntryType::None || (type == EntryType::File && _fs.remove(path));
    }

    bool Installer::saveDb(const InstalledDb &db)
    {
        const std::string   path = _layout.installed();
        const std::string   fresh = path + ".new";
        const std::string   backup = path + ".bak";

        if (!dropFile(fresh) || !_fs.writeText(fresh, dbToText(db)))
            return false;

        const EntryType current = _fs.type(path);

        if (current == EntryType::File)
        {
            if (!dropFile(backup) || !_fs.rename(path, backup))
                return false;
        }
        else if (current != EntryType::None)
            return false;

        if (!_fs.rename(fresh, path))
        {
            if (current == EntryType::File)
                _fs.rename(backup, path);
            return false;
        }
        _db = db;
        dropFile(backup);
        return true;
    }

    StartupStatus Installer::loadDb()
    {
        const std::string   path = _layout.installed();
        const std::string   backup = path + ".bak";
        bool                broken = false;

        _db = InstalledDb();
        for (const std::string &candidate : { path, backup })
        {
            const EntryType type = _fs.type(candidate);
            std::string     text;

            if (type == EntryType::None)
                continue;
            if (type != EntryType::File || !_fs.readText(candidate, text, kMaxRecordSize))
                return StartupStatus::Failed;
            if (dbFromText(text, _db))
                return StartupStatus::Ok;
            _db = InstalledDb();
            broken = true;
        }
        if (!broken)
            return StartupStatus::Ok;

        for (const std::string &candidate : { path, backup })
            if (_fs.type(candidate) == EntryType::File && (!dropFile(candidate + ".broken") || !_fs.rename(candidate, candidate + ".broken")))
                return StartupStatus::Failed;
        return StartupStatus::RecordBroken;
    }

    bool Installer::writeJournal(const Journal &journal)
    {
        const bool  moves = !journal.move.from.empty();
        std::string text = std::string("{\"schema\":") + (moves ? "2" : "1") + ",\"transaction\":" + std::to_string(journal.transaction) + ",\"operations\":[";

        for (size_t i = 0; i < journal.operations.size(); i++)
        {
            const Operation &op = journal.operations[i];

            text += i == 0 ? "\n" : ",\n";
            text += "{\"path\":" + jsonQuote(op.path) + ",\"temp\":" + jsonQuote(op.temp) + ",\"backup\":" + jsonQuote(op.backup)
                  + ",\"sha256\":" + jsonQuote(op.sha256);
            if (!op.restore.empty())
                text += ",\"restore\":" + jsonQuote(op.restore);
            text += "}";
        }
        text += "],\"dirs\":[";
        for (size_t i = 0; i < journal.newDirs.size(); i++)
            text += (i == 0 ? "" : ",") + jsonQuote(journal.newDirs[i]);
        text += "]";
        if (moves)
            text += ",\"move\":{\"from\":" + jsonQuote(journal.move.from) + ",\"to\":" + jsonQuote(journal.move.to) + ",\"temp\":" + jsonQuote(journal.move.temp) + "}";
        text += "}\n";

        const std::string fresh = tempPath("journal.new");

        return dropFile(fresh) && _fs.writeText(fresh, text) && _fs.rename(fresh, _layout.journal());
    }

    bool Installer::readJournal(Journal &journal)
    {
        Json        root;
        std::string text, error;
        uint32_t    schema = 0;

        if (!_fs.readText(_layout.journal(), text, kMaxRecordSize) || !Json::parse(text, root, error)
            || !root["schema"].toUint(schema) || (schema != 1 && schema != 2) || !root["transaction"].toUint(journal.transaction)
            || !root["operations"].isArray() || !root["dirs"].isArray())
            return false;
        for (const Json &item : root["operations"].items())
        {
            Operation op = { item["path"].str(), item["temp"].str(), item["backup"].str(), item["sha256"].str(), item["restore"].str() };

            if (!isInstalledPath(op.path) || (!op.restore.empty() && !samePath(op.restore, op.path)) || (!op.temp.empty() && !isTempName(op.temp)) || (!op.backup.empty() && !isTempName(op.backup)))
                return false;
            journal.operations.push_back(std::move(op));
        }
        for (const Json &item : root["dirs"].items())
        {
            if (!isInstalledDir(item.str()))
                return false;
            journal.newDirs.push_back(item.str());
        }
        if (schema == 2)
        {
            const Json &move = root["move"];

            journal.move = { move["from"].str(), move["to"].str(), move["temp"].str() };
            if (!isPluginMove(journal.move.from, journal.move.to) || (!journal.move.temp.empty() && !isTempName(journal.move.temp)))
                return false;
        }
        return true;
    }

    bool Installer::findExact(const std::string &path, bool &found)
    {
        std::vector<std::string>    names;
        const std::string           folder = parentOf(path);
        const EntryType             type = _fs.type(folder);

        found = false;
        if (type == EntryType::None)
            return true;
        if (type != EntryType::Directory || !_fs.list(folder, names))
            return false;
        found = std::find(names.begin(), names.end(), path.substr(folder.size() + 1)) != names.end();
        return true;
    }

    std::string Installer::exactPath(const std::string &path)
    {
        std::vector<std::string>    names;
        const std::string           folder = parentOf(path);

        if (_fs.list(folder.empty() ? _layout.plugins : _layout.target(folder), names))
            for (const std::string &name : names)
                if (samePath(folder.empty() ? name : folder + "/" + name, path))
                    return folder.empty() ? name : folder + "/" + name;
        return path;
    }

    bool Installer::undoMove(const Move &move)
    {
        if (move.from.empty())
            return true;
        if (move.temp.empty())
        {
            const EntryType from = _fs.type(move.from), to = _fs.type(move.to);

            if (from == EntryType::Error || to == EntryType::Error)
                return false;
            return from != EntryType::None || to != EntryType::File || _fs.rename(move.to, move.from);
        }

        const std::string   temp = tempPath(move.temp);
        const EntryType     type = _fs.type(temp);
        bool                hasOld, hasNew;

        if (type == EntryType::File)
            return ensureDir(parentOf(move.from)) && _fs.rename(temp, move.from);
        if (type != EntryType::None || !findExact(move.from, hasOld) || !findExact(move.to, hasNew))
            return false;
        return hasOld || !hasNew || (_fs.rename(move.to, temp) && _fs.rename(temp, move.from));
    }

    bool Installer::rollBack(const Journal &journal)
    {
        bool ok = undoMove(journal.move);

        for (auto it = journal.operations.rbegin(); it != journal.operations.rend(); ++it)
        {
            const Operation     &op = *it;
            const std::string   target = _layout.target(op.path);
            const EntryType     targetType = _fs.type(target);

            if (targetType == EntryType::Error || targetType == EntryType::Directory)
            {
                ok = false;
                continue;
            }

            if (!op.backup.empty())
            {
                const EntryType backupType = _fs.type(tempPath(op.backup));

                if (backupType == EntryType::Error)
                    ok = false;
                if (backupType != EntryType::File)
                    continue;
                if (targetType == EntryType::File && !_fs.remove(target))
                    ok = false;
                else if (!_fs.rename(tempPath(op.backup), op.restore.empty() ? target : _layout.target(op.restore)))
                    ok = false;
                continue;
            }

            const EntryType tempType = _fs.type(tempPath(op.temp));

            if (tempType == EntryType::Error)
                ok = false;
            else if (tempType == EntryType::None && targetType == EntryType::File)
            {
                std::string sha256;
                uint32_t    size;

                if (!_fs.hash(target, sha256, size))
                    ok = false;
                else if (sha256 == op.sha256 && !_fs.remove(target))
                    ok = false;
            }
        }
        for (auto it = journal.newDirs.rbegin(); it != journal.newDirs.rend(); ++it)
        {
            const std::string           path = _layout.target(*it);
            std::vector<std::string>    names;

            if (_fs.type(path) == EntryType::Directory && _fs.list(path, names) && names.empty())
                _fs.removeDir(path);
        }
        return ok;
    }

    bool Installer::ensureDir(const std::string &path)
    {
        const EntryType type = _fs.type(path);

        if (type == EntryType::Directory)
            return true;
        if (type != EntryType::None)
            return false;

        const std::string parent = parentOf(path);

        if (!parent.empty() && parent.back() != ':' && !ensureDir(parent))
            return false;
        return _fs.makeDir(path);
    }

    StartupStatus Installer::start()
    {
        StartupStatus status;

        _ready = false;
        if (!ensureDir(_layout.temp()))
            return StartupStatus::Failed;
        status = loadDb();
        if (status == StartupStatus::Failed)
            return status;

        const EntryType journalType = _fs.type(_layout.journal());

        if (journalType == EntryType::File)
        {
            Journal journal;

            if (!readJournal(journal))
                return StartupStatus::Failed;
            if (journal.transaction != _db.transaction)
            {
                if (!rollBack(journal))
                    return StartupStatus::Failed;
                if (status == StartupStatus::Ok)
                    status = StartupStatus::RolledBack;
            }
            if (!_fs.remove(_layout.journal()))
                return StartupStatus::Failed;
        }
        else if (journalType != EntryType::None)
            return StartupStatus::Failed;

        cleanTemp();
        _ready = true;
        return status;
    }

    bool Installer::cleanTemp()
    {
        std::vector<std::string>    names;
        bool                        ok = true;

        if (_fs.type(_layout.journal()) != EntryType::None || !_fs.list(_layout.temp(), names))
            return false;
        for (const std::string &name : names)
            ok = dropFile(tempPath(name)) && ok;
        return ok;
    }

    const InstalledEntry *Installer::find(const std::string &id, const std::string &titleId) const
    {
        for (const InstalledEntry &entry : _db.entries)
            if (entry.id == id && entry.titleId == titleId)
                return &entry;
        return nullptr;
    }

    const InstalledFile *Installer::findPlaced(const std::string &path) const
    {
        for (const InstalledEntry &entry : _db.entries)
            for (const InstalledFile &file : entry.files)
                if (file.placed && samePath(file.path, path))
                    return &file;
        return nullptr;
    }

    bool Installer::isSameItem(const InstallPlan &plan, const std::string &path, const std::string &sha256) const
    {
        const InstalledEntry *entry = find(plan.id, plan.titleId);

        if (!plan.current.empty() && sha256 == plan.current
            && std::any_of(plan.files.begin(), plan.files.end(), [&](const PlanFile &file) { return file.isPlugin && samePath(file.path, path); }))
            return true;
        return entry != nullptr && std::any_of(entry->files.begin(), entry->files.end(), [&](const InstalledFile &file)
               { return file.isPlugin && file.placed && file.sha256 == sha256 && samePath(file.path, path); });
    }

    bool Installer::makePlan(const Catalog &catalog, const Plugin &plugin, const Version &version, const Game &game,
                             bool allowLocalHttp, InstallPlan &out)
    {
        VersionFiles source;

        out = InstallPlan();
        if (!plugin.supports(version, static_cast<size_t>(&game - catalog.games.data())) || !loadVersion(catalog, version, allowLocalHttp, source))
            return false;
        out.id = plugin.id;
        out.name = plugin.name.en;
        out.version = version.name;
        out.titleId = game.titleId;
        out.gameName = game.name.en;
        out.downloadSize = version.downloadSize;
        out.requiredSize = version.requiredSize;
        out.oldFormat = version.isOldFormat();
        for (const CatalogArchive &archive : source.archives)
            out.archives.push_back({ archive.url, archive.sha256, "a" + std::to_string(out.archives.size()) + ".zip", archive.size });
        for (const CatalogFile &file : source.files)
        {
            PlanFile planned;

            planned.url = file.url;
            planned.path = resolveCatalogPath(file.path, game.titleId);
            planned.sha256 = file.sha256;
            planned.member = file.member;
            planned.archive = file.archive;
            planned.size = file.size;
            planned.isPlugin = file.isPlugin;
            planned.temp = "d" + std::to_string(out.files.size()) + ".part";
            if (planned.path.empty())
                return false;
            out.files.push_back(std::move(planned));
        }
        return !out.files.empty();
    }

    bool Installer::aimAt(InstallPlan &plan, const std::string &path, const std::string &current)
    {
        if (checkRecordPath(path, plan.titleId) != PathKind::Plugin || !isSha256(current))
            return false;
        for (PlanFile &file : plan.files)
            if (file.isPlugin)
            {
                plan.origin = file.path == path ? std::string() : file.path;
                plan.current = current;
                file.path = path;
                return true;
            }
        return false;
    }

    uint32_t Installer::sizeOf(const std::string &fullPath)
    {
        uint32_t size = 0;

        return _fs.size(fullPath, size) ? size : 0;
    }

    static bool isOtherPlugin(const std::string &path, const std::string &pluginPath)
    {
        const std::string lower = toLowerAscii(path.substr(path.rfind('/') + 1));

        return lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".3gx") == 0 && !samePath(path, pluginPath);
    }

    static bool isMovedPlugin(const InstalledFile &file, const std::string &pluginPath)
    {
        return file.isPlugin && file.placed && !file.origin.empty() && !samePath(file.path, pluginPath);
    }

    uint32_t Installer::precheckSize(const InstallPlan &plan, const std::string &pluginPath)
    {
        const std::string           folder = parentOf(pluginPath);
        std::vector<std::string>    names;
        uint32_t                    total = sizeOf(_layout.target(pluginPath));

        if (const InstalledEntry *entry = find(plan.id, plan.titleId))
            for (const InstalledFile &file : entry->files)
                if (isMovedPlugin(file, pluginPath))
                    total += sizeOf(_layout.target(file.path));
        if (!folder.empty() && _fs.list(_layout.target(folder), names))
            for (const std::string &name : names)
                if (isOtherPlugin(folder + "/" + name, pluginPath))
                    total += sizeOf(_layout.target(folder + "/" + name));
        return total;
    }

    uint32_t Installer::installSize(const InstallPlan &plan)
    {
        std::string pluginPath;
        uint32_t    total = 0;

        for (const PlanFile &file : plan.files)
        {
            total += file.size + sizeOf(_layout.target(file.path));
            if (file.isPlugin)
                pluginPath = file.path;
        }
        for (const InstalledEntry &old : _db.entries)
        {
            const bool replaced = (old.id == plan.id && old.titleId == plan.titleId)
                || std::any_of(old.files.begin(), old.files.end(), [&](const InstalledFile &file) { return file.isPlugin && samePath(file.path, pluginPath); });

            for (const InstalledFile &file : old.files)
                if (replaced && file.isPlugin && file.placed
                    && std::none_of(plan.files.begin(), plan.files.end(), [&](const PlanFile &item) { return samePath(item.path, file.path); }))
                    total += sizeOf(_layout.target(file.path));
        }
        return total;
    }

    Precheck Installer::precheck(const InstallPlan &plan)
    {
        Precheck                    result;
        std::string                 pluginPath, sha256;
        uint32_t                    size;

        result.path = plan.titleId;
        if (!_ready)
            return result;
        for (const PlanFile &file : plan.files)
            if (file.isPlugin)
                pluginPath = file.path;
        _fs.progress().begin(Str::CheckingSd, Unit::Bytes, precheckSize(plan, pluginPath));

        const EntryType type = _fs.type(_layout.target(pluginPath));

        if (type != EntryType::None)
        {
            result.path = pluginPath;
            if (type != EntryType::File || !_fs.hash(_layout.target(pluginPath), sha256, size))
                return result;
            result.replaces = !isSameItem(plan, pluginPath, sha256);
            if (result.replaces)
                for (const InstalledEntry &entry : _db.entries)
                    for (const InstalledFile &file : entry.files)
                        if (file.isPlugin && file.placed && file.sha256 == sha256 && samePath(file.path, pluginPath))
                        {
                            result.replacedName = entry.name;
                            result.replacedId = entry.id;
                        }
        }

        if (const InstalledEntry *entry = find(plan.id, plan.titleId))
            for (const InstalledFile &file : entry->files)
                if (isMovedPlugin(file, pluginPath) && _fs.type(_layout.target(file.path)) == EntryType::File)
                {
                    if (!_fs.hash(_layout.target(file.path), sha256, size))
                    {
                        result.path = file.path;
                        return result;
                    }
                    if (sha256 == file.sha256)
                        result.movedPath = file.path;
                }

        const std::string           folderPath = parentOf(pluginPath);
        std::vector<std::string>    names;

        if (!folderPath.empty())
        {
            const std::string   folder = _layout.target(folderPath);
            const EntryType     folderType = _fs.type(folder);

            result.path = folderPath;
            if (folderType != EntryType::None && (folderType != EntryType::Directory || !_fs.list(folder, names)))
                return result;
        }
        for (const std::string &name : names)
        {
            const std::string path = folderPath + "/" + name;

            if (!isOtherPlugin(path, pluginPath) || _fs.type(_layout.target(path)) == EntryType::Directory)
                continue;
            if (!_fs.hash(_layout.target(path), sha256, size))
            {
                result.path = path;
                return result;
            }
            if (!isSameItem(plan, path, sha256))
                result.others.push_back(name);
        }
        result.ok = true;
        return result;
    }

    InstallResult Installer::install(const InstallPlan &plan, bool allowReplace, const std::function<bool()> &cancelled)
    {
        InstallResult   result;
        Journal         journal;
        InstalledEntry  entry;
        std::string     sha256;
        uint32_t        size = 0;

        const auto stop = [&](InstallStatus status, const std::string &path)
        {
            result.status = status;
            result.path = path;
            return result;
        };

        if (!_ready)
            return stop(InstallStatus::Failed, _layout.home);
        _fs.progress().begin(Str::Verifying, Unit::Bytes, installSize(plan));

        for (const PlanFile &file : plan.files)
        {
            if (cancelled && cancelled())
                return stop(InstallStatus::Cancelled, file.path);
            const PathKind kind = file.isPlugin && !plan.current.empty() ? checkRecordPath(file.path, plan.titleId) : checkInstalledPath(file.path, plan.titleId);

            if (kind != (file.isPlugin ? PathKind::Plugin : PathKind::Data) || !isTempName(file.temp))
                return stop(InstallStatus::Failed, file.path);
            if (!_fs.hash(tempPath(file.temp), sha256, size))
                return stop(InstallStatus::Failed, file.path);
            if (size != file.size || sha256 != file.sha256)
                return stop(InstallStatus::BadFile, file.path);
        }

        entry.id = plan.id;
        entry.name = plan.name;
        entry.version = plan.version;
        entry.titleId = plan.titleId;
        entry.gameName = plan.gameName;

        std::string pluginPath;
        const auto  addOperation = [&](const std::string &path, const std::string &temp, bool hasOld, const std::string &sha)
        {
            const std::string number = std::to_string(journal.operations.size());

            journal.operations.push_back({ path, temp, hasOld ? "b" + number + ".bak" : std::string(), sha, std::string() });
        };

        for (const PlanFile &file : plan.files)
        {
            const std::string   target = _layout.target(file.path);
            const EntryType     type = _fs.type(target);
            InstalledFile       record = { file.path, file.sha256, true, file.isPlugin, file.isPlugin ? plan.origin : std::string() };

            if (type == EntryType::Error || type == EntryType::Directory)
                return stop(InstallStatus::Failed, file.path);
            if (type == EntryType::None)
                addOperation(file.path, file.temp, false, file.sha256);
            else
            {
                if (!_fs.hash(target, sha256, size))
                    return stop(InstallStatus::Failed, file.path);
                if (file.isPlugin)
                {
                    if (!allowReplace && !isSameItem(plan, file.path, sha256))
                        return stop(InstallStatus::NeedsConfirm, file.path);
                    addOperation(file.path, file.temp, true, file.sha256);

                    const std::string exact = exactPath(file.path);

                    if (exact != file.path)
                        journal.operations.back().restore = exact;
                }
                else
                {
                    const InstalledFile *known = findPlaced(file.path);

                    record.sha256 = known != nullptr ? known->sha256 : sha256;
                    record.placed = known != nullptr;
                    if (sha256 != file.sha256)
                        result.kept.push_back(file.path);
                }
            }
            if (file.isPlugin)
                pluginPath = file.path;
            entry.files.push_back(std::move(record));
        }

        InstalledDb next;

        next.transaction = _db.transaction + 1;
        next.dirs = _db.dirs;
        for (const InstalledEntry &old : _db.entries)
        {
            const bool  sameEntry = old.id == plan.id && old.titleId == plan.titleId;
            bool        replaced = sameEntry;

            for (const InstalledFile &file : old.files)
                replaced = replaced || (file.isPlugin && samePath(file.path, pluginPath));
            if (!replaced)
            {
                next.entries.push_back(old);
                continue;
            }
            for (const InstalledFile &file : old.files)
            {
                const bool known = std::any_of(entry.files.begin(), entry.files.end(),
                                               [&](const InstalledFile &f) { return samePath(f.path, file.path); });

                if (known)
                    continue;
                if (!file.isPlugin)
                    entry.files.push_back(file);
                else if (file.placed && _fs.type(_layout.target(file.path)) == EntryType::File
                         && _fs.hash(_layout.target(file.path), sha256, size) && sha256 == file.sha256)
                    addOperation(file.path, std::string(), true, std::string());
            }
        }
        next.entries.push_back(entry);

        std::set<std::string> dirs;

        for (const Operation &op : journal.operations)
            for (std::string dir = parentOf(op.path); !dir.empty(); dir = parentOf(dir))
                if (_fs.type(_layout.target(dir)) == EntryType::None)
                    dirs.insert(dir);
        journal.newDirs.assign(dirs.begin(), dirs.end());
        for (const std::string &dir : journal.newDirs)
            if (!hasPath(next.dirs, dir))
                next.dirs.push_back(dir);
        journal.transaction = next.transaction;

        if (cancelled && cancelled())
            return stop(InstallStatus::Cancelled, std::string());
        _fs.progress().begin(Str::Installing, Unit::Files, static_cast<uint32_t>(journal.operations.size()));
        if (!ensureDir(_layout.plugins))
            return stop(InstallStatus::Failed, _layout.plugins);
        if (!writeJournal(journal))
            return stop(InstallStatus::Failed, _layout.journal());

        std::string failedPath;
        bool        ok = true;
        uint32_t    placed = 0;

        for (const Operation &op : journal.operations)
        {
            const std::string target = _layout.target(op.path);

            ok = ensureDir(parentOf(target))
                && (op.backup.empty() || _fs.rename(target, tempPath(op.backup)))
                && (op.temp.empty() || _fs.rename(tempPath(op.temp), target));
            if (!ok)
            {
                failedPath = op.path;
                break;
            }
            _fs.progress().reach(++placed);
        }

        if (ok && !saveDb(next))
        {
            ok = false;
            failedPath = _layout.installed();
        }
        if (!ok)
        {
            if (!rollBack(journal) || !_fs.remove(_layout.journal()))
            {
                _ready = false;
                return stop(InstallStatus::RollbackFailed, failedPath);
            }
            return stop(InstallStatus::Failed, failedPath);
        }

        if (!_fs.remove(_layout.journal()))
            _ready = false;
        else
            cleanTemp();
        result.status = InstallStatus::Ok;
        return result;
    }

    const InstalledEntry *Installer::ownerOf(const std::string &fullPath) const
    {
        const std::string path = pathInside(fullPath, _layout.plugins);

        if (!path.empty())
            for (const InstalledEntry &entry : _db.entries)
                for (const InstalledFile &file : entry.files)
                    if (file.isPlugin && file.placed && samePath(file.path, path))
                        return &entry;
        return nullptr;
    }

    FileStatus Installer::checkPresent(const std::string &fullPath, uint32_t size)
    {
        if (!_ready)
            return FileStatus::NotReady;

        PluginFileName  name;
        const EntryType type = _fs.type(fullPath);
        uint32_t        now;

        if (type == EntryType::None)
            return FileStatus::Missing;
        if (type != EntryType::File || !splitPluginPath(fullPath, name) || !_fs.size(fullPath, now))
            return FileStatus::Failed;
        return now == size ? FileStatus::Ok : FileStatus::Changed;
    }

    FileCheck Installer::checkFile(const std::string &fullPath, uint32_t size)
    {
        FileCheck               result;
        const InstalledEntry    *owner = ownerOf(fullPath);
        PluginFileName          name;
        std::string             titleId;

        _fs.progress().begin(Str::CheckingSd, owner != nullptr ? Unit::Bytes : Unit::None, size);
        result.status = checkPresent(fullPath, size);
        if (result.status != FileStatus::Ok)
            return result;
        if (owner != nullptr)
        {
            const std::string   path = pathInside(fullPath, _layout.plugins);
            std::string         sha256;
            uint32_t            now;

            if (!_fs.hash(fullPath, sha256, now))
            {
                result.status = FileStatus::Failed;
                return result;
            }
            for (const InstalledFile &file : owner->files)
                if (file.isPlugin && file.placed && samePath(file.path, path) && file.sha256 == sha256)
                {
                    result.ownerId = owner->id;
                    result.ownerTitle = owner->titleId;
                }
        }

        splitPluginPath(fullPath, name);
        if (placeOf(name, _layout.plugins, titleId) == PluginPlace::Game)
        {
            std::vector<std::string> names;

            if (!_fs.list(name.folder, names))
            {
                result.status = FileStatus::Failed;
                return result;
            }
            for (const std::string &other : names)
            {
                const std::string   path = name.folder + "/" + other;
                PluginFileName      file;

                if (splitPluginPath(path, file) && !file.isDisabled() && !samePath(path, fullPath) && _fs.type(path) == EntryType::File)
                    result.others.push_back(other);
            }
        }
        return result;
    }

    FileResult Installer::moveFile(const std::string &from, const std::string &to, uint32_t size)
    {
        PluginFileName      source, target;
        const FileStatus    present = checkPresent(from, size);

        _fs.progress().begin(Str::Working, Unit::Files, 1);
        if (present != FileStatus::Ok)
            return { present, from };
        if (!isPluginMove(from, to) || !splitPluginPath(from, source) || !splitPluginPath(to, target))
            return { FileStatus::BadName, to };
        if (source.base != target.base)
        {
            const NameError error = checkBaseName(target.base);

            if (error != NameError::None)
                return { error == NameError::Bad ? FileStatus::BadName : FileStatus::TooLong, to };
        }
        if (to.size() > from.size() && checkPluginPathLength(target, _layout.plugins) != NameError::None)
            return { FileStatus::TooLong, to };

        PluginFileName other = target;

        other.suffix = target.isDisabled() ? "" : ".bk";
        for (const std::string &path : { to, other.path() })
        {
            const EntryType type = samePath(path, from) ? EntryType::None : _fs.type(path);

            if (type == EntryType::Error)
                return { FileStatus::Failed, path };
            if (type != EntryType::None)
                return { FileStatus::Exists, path };
        }

        const std::string   oldPath = pathInside(from, _layout.plugins), newPath = pathInside(to, _layout.plugins);
        InstalledDb         next = _db;

        next.transaction++;
        if (!oldPath.empty())
            for (InstalledEntry &entry : next.entries)
                for (InstalledFile &file : entry.files)
                    if (file.isPlugin && file.placed && samePath(file.path, oldPath))
                    {
                        if (checkRecordPath(newPath, entry.titleId) != PathKind::Plugin)
                            return { FileStatus::BadName, to };
                        if (file.origin.empty())
                            file.origin = file.path;
                        file.path = newPath;
                        if (file.origin == file.path)
                            file.origin.clear();
                    }

        Journal     journal;
        const bool  sameName = samePath(from, to);

        journal.transaction = next.transaction;
        journal.move = { from, to, sameName ? "m0.bak" : "" };
        if ((sameName && !dropFile(tempPath("m0.bak"))) || !writeJournal(journal))
            return { FileStatus::Failed, _layout.journal() };

        const bool moved = sameName ? _fs.rename(from, tempPath("m0.bak")) && _fs.rename(tempPath("m0.bak"), to) : _fs.rename(from, to);

        if (!moved || !saveDb(next))
        {
            if (rollBack(journal) && _fs.remove(_layout.journal()))
                return { FileStatus::Failed, from };
            _ready = false;
            return { FileStatus::RollbackFailed, from };
        }
        if (!_fs.remove(_layout.journal()))
            _ready = false;
        _fs.progress().reach(1);
        return { FileStatus::Ok, to };
    }

    FileResult Installer::chooseFile(const std::string &folder, const std::string &chosen)
    {
        struct Step
        {
            std::string from, to;
            uint32_t    size;
        };

        std::vector<std::string>    names;
        std::vector<Step>           steps;
        Step                        enable;
        bool                        isFound = chosen.empty();

        if (!_fs.list(folder, names))
            return { FileStatus::Failed, folder };
        for (const std::string &name : names)
        {
            const std::string   path = folder + "/" + name;
            const bool          isChosen = samePath(path, chosen);
            PluginFileName      file;
            uint32_t            size = 0;

            if (!splitPluginPath(path, file) || _fs.type(path) != EntryType::File)
                continue;
            if (!_fs.size(path, size))
                return { FileStatus::Failed, path };
            isFound = isFound || isChosen;
            if (isChosen == !file.isDisabled())
                continue;
            file.suffix = isChosen ? "" : ".bk";
            if (isChosen)
                enable = { path, file.path(), size };
            else
                steps.push_back({ path, file.path(), size });
        }
        if (!isFound)
            return { FileStatus::Missing, chosen };
        if (!enable.from.empty())
            steps.push_back(enable);
        for (size_t i = 0; i < steps.size(); i++)
        {
            const FileResult result = moveFile(steps[i].from, steps[i].to, steps[i].size);

            if (result.status == FileStatus::Ok)
                continue;
            for (; i > 0 && result.status != FileStatus::RollbackFailed; i--)
                if (moveFile(steps[i - 1].to, steps[i - 1].from, steps[i - 1].size).status != FileStatus::Ok)
                    return { FileStatus::RollbackFailed, steps[i - 1].from };
            return result;
        }
        return { FileStatus::Ok, enable.from.empty() ? chosen : enable.to };
    }

    DeleteResult Installer::deleteFile(const std::string &fullPath, uint32_t size, bool isOwned)
    {
        DeleteResult    result;
        const FileCheck check = checkFile(fullPath, size);

        result.status = check.status;
        if (check.status != FileStatus::Ok)
            return result;
        if (check.isOwned() != isOwned)
            result.status = FileStatus::Changed;
        else if (isOwned)
        {
            result.removedEntry = true;
            result.removal = remove(check.ownerId, check.ownerTitle);
        }
        else
        {
            _fs.progress().begin(Str::Removing, Unit::Files, 1);
            if (_fs.remove(fullPath))
                _fs.progress().reach(1);
            else
                result.status = FileStatus::Failed;
        }
        return result;
    }

    void Installer::removeTrackedDirs(const std::string &path, std::vector<std::string> &dirs)
    {
        for (std::string dir = parentOf(path); !dir.empty(); dir = parentOf(dir))
        {
            std::vector<std::string> names;

            if (!hasPath(dirs, dir) || !_fs.list(_layout.target(dir), names) || !names.empty() || !_fs.removeDir(_layout.target(dir)))
                return;
            dirs.erase(std::remove_if(dirs.begin(), dirs.end(), [&](const std::string &item) { return samePath(item, dir); }), dirs.end());
        }
    }

    RemoveResult Installer::remove(const std::string &id, const std::string &titleId)
    {
        RemoveResult    result;
        InstalledDb     next = _db;
        const auto      it = std::find_if(next.entries.begin(), next.entries.end(),
                                          [&](const InstalledEntry &e) { return e.id == id && e.titleId == titleId; });

        if (!_ready || it == next.entries.end())
            return result;

        InstalledEntry              entry = std::move(*it);
        std::vector<InstalledFile>  left;
        uint32_t                    handled = 0;
        const auto                  isOurs = [&](const InstalledFile &file)
        {
            return file.placed && checkRecordPath(file.path, entry.titleId) != PathKind::Invalid;
        };
        const uint32_t              total = static_cast<uint32_t>(std::count_if(entry.files.begin(), entry.files.end(), isOurs));

        _fs.progress().begin(Str::Removing, Unit::Files, total);
        next.entries.erase(it);
        for (const InstalledFile &file : entry.files)
        {
            const std::string   target = _layout.target(file.path);
            std::string         sha256;
            uint32_t            size;
            bool                shared = false;

            if (!isOurs(file))
                continue;
            _fs.progress().reach(handled++);

            for (InstalledEntry &other : next.entries)
                for (InstalledFile &otherFile : other.files)
                    if (samePath(otherFile.path, file.path))
                    {
                        otherFile.placed = true;
                        otherFile.sha256 = file.sha256;
                        shared = true;
                    }
            if (shared)
            {
                result.keptShared.push_back(file.path);
                continue;
            }

            const EntryType type = _fs.type(target);

            if (type == EntryType::None)
                continue;
            if (type != EntryType::File || !_fs.hash(target, sha256, size))
            {
                result.failed.push_back(file.path);
                left.push_back(file);
            }
            else if (sha256 != file.sha256)
                result.keptChanged.push_back(file.path);
            else if (!_fs.remove(target))
            {
                result.failed.push_back(file.path);
                left.push_back(file);
            }
            else
                removeTrackedDirs(file.path, next.dirs);
        }

        _fs.progress().reach(total);

        if (!left.empty())
        {
            entry.files = std::move(left);
            next.entries.push_back(std::move(entry));
        }
        result.ok = saveDb(next) && result.failed.empty();
        return result;
    }
}
