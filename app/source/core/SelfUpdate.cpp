#include "core/SelfUpdate.hpp"
#include "core/Json.hpp"
#include "core/SafePath.hpp"
#include "core/Text.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace core
{
    static constexpr std::string_view   kExtension = ".3dsx", kOld = "-old";
    static constexpr int                kMaxBackups = 99, kRestoreTries = 3;
    static constexpr size_t             kMaxRecord = 4096, kMaxAppPath = 240;

    static bool takePart(std::string_view text, size_t &pos, uint32_t &out)
    {
        const size_t start = pos;

        out = 0;
        while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9' && pos - start < 6)
            out = out * 10 + static_cast<uint32_t>(text[pos++] - '0');
        return pos != start;
    }

    bool parseAppVersion(std::string_view text, AppVersion &out)
    {
        AppVersion  version;
        size_t      pos = 0;

        out = AppVersion();
        if (!takePart(text, pos, version.major) || pos >= text.size() || text[pos++] != '.' || !takePart(text, pos, version.minor)
            || pos >= text.size() || text[pos++] != '.' || !takePart(text, pos, version.build) || pos != text.size())
            return false;
        out = version;
        return true;
    }

    bool isNewerApp(std::string_view next, std::string_view current)
    {
        AppVersion a, b;

        if (!parseAppVersion(next, a) || !parseAppVersion(current, b))
            return false;
        if (a.major != b.major)
            return a.major > b.major;
        return a.minor != b.minor ? a.minor > b.minor : a.build > b.build;
    }

    bool isAppPath(std::string_view path)
    {
        constexpr std::string_view  kRoot = "sdmc:/";
        const std::string           lower = toLowerAscii(path);

        if (path.size() > kMaxAppPath || !isValidUtf8(path) || path.substr(0, kRoot.size()) != kRoot || lower.size() <= kRoot.size() + kExtension.size()
            || lower.compare(lower.size() - kExtension.size(), kExtension.size(), kExtension) != 0)
            return false;
        for (size_t start = kRoot.size(); start <= path.size();)
        {
            const size_t            end = std::min(path.find('/', start), path.size());
            const std::string_view  part = path.substr(start, end - start);

            if (part.empty() || part == "." || part == ".." || part.find_first_of("\\:*?\"<>|") != std::string_view::npos)
                return false;
            start = end + 1;
        }
        return true;
    }

    static uint32_t word(const uint8_t *data)
    {
        return static_cast<uint32_t>(data[0]) | static_cast<uint32_t>(data[1]) << 8 | static_cast<uint32_t>(data[2]) << 16 | static_cast<uint32_t>(data[3]) << 24;
    }

    bool isHomebrewFile(FileSystem &fs, const std::string &path)
    {
        constexpr uint32_t                  kHeader = 0x20, kLongHeader = 0x2C;
        std::array<uint8_t, kHeader>        header;
        const std::unique_ptr<ByteSource>   source = fs.type(path) == EntryType::File ? fs.open(path) : nullptr;

        if (!source || source->size() < kHeader || !source->read(0, header.data(), header.size()) || std::memcmp(header.data(), "3DSX", 4) != 0)
            return false;

        const uint32_t headerSize = word(&header[4]) & 0xFFFF, relocationSize = word(&header[4]) >> 16;
        const uint32_t code = word(&header[0x10]), constants = word(&header[0x14]), data = word(&header[0x18]), zeros = word(&header[0x1C]);

        return (headerSize == kHeader || headerSize == kLongHeader) && code != 0 && zeros <= data
            && static_cast<uint64_t>(headerSize) + relocationSize * 3ull + code + constants + (data - zeros) <= source->size();
    }

    static bool isSameFile(FileSystem &fs, const std::string &path, const std::string &sha256)
    {
        std::string now;
        uint32_t    size = 0;

        return fs.type(path) == EntryType::File && fs.hash(path, now, size) && now == sha256;
    }

    static std::string backupName(const std::string &target, int number)
    {
        const size_t stem = target.size() - kExtension.size();

        return target.substr(0, stem) + std::string(kOld) + (number == 1 ? std::string() : std::to_string(number)) + target.substr(stem);
    }

    static std::string pickBackup(FileSystem &fs, const std::string &target)
    {
        for (int i = 1; i <= kMaxBackups; i++)
        {
            const std::string   path = backupName(target, i);
            const EntryType     type = fs.type(path);

            if (type == EntryType::None)
                return path;
            if (type == EntryType::Error)
                break;
        }
        return std::string();
    }

    static bool restoreApp(FileSystem &fs, const AppPaths &paths, const std::string &backup, const std::string &original)
    {
        for (int i = 0; i < kRestoreTries; i++)
        {
            if (isSameFile(fs, paths.target, original))
                return true;
            if (!isSameFile(fs, backup, original))
                continue;
            if (fs.type(paths.target) == EntryType::File && !fs.rename(paths.target, paths.temp))
                fs.remove(paths.target);
            if (fs.type(paths.target) == EntryType::None)
                fs.rename(backup, paths.target);
        }
        return isSameFile(fs, paths.target, original);
    }

    AppSwapResult swapApp(FileSystem &fs, const AppPaths &paths, const AppPackage &package)
    {
        AppSwapResult   result;
        std::string     original, fresh;
        uint32_t        size = 0, originalSize = 0;

        if (!isAppPath(paths.target) || fs.type(paths.target) != EntryType::File || !fs.size(paths.target, originalSize))
            return result;
        fs.progress().begin(Str::Installing, Unit::Bytes, package.size * 2 + originalSize);
        result.status = AppSwapStatus::BadNewFile;
        if (!fs.hash(paths.temp, fresh, size) || size != package.size || fresh != package.sha256 || !isHomebrewFile(fs, paths.temp))
            return result;
        result.status = AppSwapStatus::BadTarget;
        if (!fs.hash(paths.target, original, size))
            return result;
        result.backup = pickBackup(fs, paths.target);
        if (result.backup.empty())
            return result;
        result.status = AppSwapStatus::Restored;
        if ((fs.type(paths.record) != EntryType::None && !fs.remove(paths.record))
            || !fs.writeText(paths.record, "{\"target\":" + jsonQuote(paths.target) + ",\"backup\":" + jsonQuote(result.backup) + ",\"original\":" + jsonQuote(original)
                             + ",\"sha256\":" + jsonQuote(package.sha256) + "}\n"))
            return result;

        if (fs.rename(paths.target, result.backup) && fs.rename(paths.temp, paths.target) && isSameFile(fs, paths.target, package.sha256))
        {
            result.status = AppSwapStatus::Ok;
            if (fs.remove(result.backup))
                fs.remove(paths.record);
            return result;
        }
        fs.progress().begin(Str::Working, Unit::None);
        if (restoreApp(fs, paths, result.backup, original))
            fs.remove(paths.record);
        else
            result.status = AppSwapStatus::RestoreFailed;
        return result;
    }

    void recoverApp(FileSystem &fs, const AppPaths &paths, std::string &running)
    {
        std::string text, error;
        Json        json;

        if (fs.type(paths.record) != EntryType::File || !fs.readText(paths.record, text, kMaxRecord))
            return;
        fs.progress().begin(Str::CheckingSd, Unit::None);

        AppPaths            found = paths;
        const bool          isRead = Json::parse(text, json, error);
        const std::string   &backup = json["backup"].str(), &original = json["original"].str(), &fresh = json["sha256"].str();
        bool                isOurs = false;

        found.target = json["target"].str();
        if (isRead && isAppPath(found.target) && isSha256(original) && isSha256(fresh))
            for (int i = 1; i <= kMaxBackups && !isOurs; i++)
                isOurs = backup == backupName(found.target, i);
        if (!isOurs)
        {
            fs.remove(paths.record);
            return;
        }
        if (fs.type(backup) == EntryType::None)
        {
            if (fs.type(found.target) == EntryType::File)
                fs.remove(paths.record);
            return;
        }
        if (isSameFile(fs, found.target, fresh))
        {
            if (isSameFile(fs, backup, original) && !fs.remove(backup))
                return;
        }
        else if (isHomebrewFile(fs, found.target))
        {
            fs.remove(paths.record);
            return;
        }
        else if (!restoreApp(fs, found, backup, original))
            return;
        if (foldCase(running) == foldCase(backup))
            running = found.target;
        fs.remove(paths.record);
    }
}
