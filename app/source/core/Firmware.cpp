#include "core/Firmware.hpp"
#include "core/SafePath.hpp"
#include "core/Sha256.hpp"
#include "core/Text.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace core
{
    static constexpr std::string_view   kName = "Luma3DS";
    static constexpr std::string_view   kTitle = "Luma3DS v";
    static constexpr std::string_view   kFork = "-yota";
    static constexpr size_t             kChunk = 8 * 1024, kOverlap = 128, kMaxVersionText = 64;
    static constexpr int                kMaxBackups = 99, kRestoreTries = 3;

    static bool isDigit(char c) { return c >= '0' && c <= '9'; }

    static bool takeNumber(std::string_view text, size_t &pos, uint32_t &out)
    {
        const size_t start = pos;

        out = 0;
        while (pos < text.size() && isDigit(text[pos]))
        {
            if (pos - start >= 6)
                return false;
            out = out * 10 + static_cast<uint32_t>(text[pos++] - '0');
        }
        return pos != start;
    }

    bool parseLumaVersion(std::string_view text, LumaVersion &out)
    {
        LumaVersion version;
        size_t      pos = 1;

        out = LumaVersion();
        if (text.empty() || text[0] != 'v' || !takeNumber(text, pos, version.major) || pos >= text.size() || text[pos++] != '.'
            || !takeNumber(text, pos, version.minor))
            return false;
        if (pos < text.size() && text[pos] == '.' && !takeNumber(text, ++pos, version.build))
            return false;
        if (text.substr(pos, kFork.size()) == kFork)
        {
            pos += kFork.size();
            if (!takeNumber(text, pos, version.fork))
                return false;
            version.isFork = true;
        }
        if (pos < text.size() && text[pos] != '-')
            return false;
        version.isModified = pos < text.size();
        out = version;
        return true;
    }

    static int order(uint32_t a, uint32_t b) { return a < b ? -1 : a > b ? 1 : 0; }

    int compareBase(const LumaVersion &a, const LumaVersion &b)
    {
        if (a.major != b.major)
            return order(a.major, b.major);
        return a.minor != b.minor ? order(a.minor, b.minor) : order(a.build, b.build);
    }

    int compareLuma(const LumaVersion &a, const LumaVersion &b)
    {
        const int base = compareBase(a, b);

        if (base != 0)
            return base;
        return a.fork != b.fork ? order(a.fork, b.fork) : order(a.isModified ? 1 : 0, b.isModified ? 1 : 0);
    }

    bool isForkRelease(std::string_view text)
    {
        LumaVersion version;

        return parseLumaVersion(text, version) && version.isFork && !version.isModified;
    }

    bool isForkText(std::string_view text) { return text.find(kFork) != std::string_view::npos; }

    std::string plainRevision(std::string_view text)
    {
        constexpr std::string_view  kDirty = "-dirty";
        std::string                 out(text);

        if (out.size() >= kDirty.size() && out.compare(out.size() - kDirty.size(), kDirty.size(), kDirty) == 0)
            out.resize(out.size() - kDirty.size());

        const size_t commit = out.rfind("-g");

        if (commit == std::string::npos || commit == 0)
            return out;

        size_t start = commit;

        while (start > 0 && isDigit(out[start - 1]))
            start--;
        if (start < commit && start > 0 && out[start - 1] == '-')
            out.erase(start, commit + 2 - start);
        return out;
    }

    bool isFirmUrl(std::string_view url, bool allowLocalHttp)
    {
        constexpr std::string_view  kRelease = "https://github.com/Yota1430/MyLuma3DS/releases/download/";
        constexpr std::string_view  kLocal = "http://127.0.0.1";
        constexpr std::string_view  kFile = "/boot.firm";

        if (!isAllowedUrl(url, allowLocalHttp) || url.size() < kFile.size() || url.substr(url.size() - kFile.size()) != kFile)
            return false;
        if (allowLocalHttp && url.substr(0, kLocal.size()) == kLocal)
            return url[kLocal.size()] == '/' || url[kLocal.size()] == ':';
        if (url.substr(0, kRelease.size()) != kRelease || url.size() <= kRelease.size() + kFile.size())
            return false;

        const std::string_view tag = url.substr(kRelease.size(), url.size() - kRelease.size() - kFile.size());

        return tag[0] != '.' && std::all_of(tag.begin(), tag.end(), [](char c)
        {
            return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '_';
        });
    }

    static bool isVersionChar(char c)
    {
        return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '_';
    }

    static std::string findVersion(std::string_view text, size_t starts)
    {
        for (size_t at = text.find(kTitle); at != std::string_view::npos && at < starts; at = text.find(kTitle, at + 1))
        {
            const size_t    begin = at + kTitle.size() - 1;
            size_t          end = begin + 1;

            while (end < text.size() && end - begin < kMaxVersionText && isVersionChar(text[end]))
                end++;

            const std::string_view  version = text.substr(begin, end - begin);
            LumaVersion             parsed;

            if (parseLumaVersion(version, parsed))
                return std::string(version);
        }
        return std::string();
    }

    static uint32_t word(const uint8_t *data)
    {
        return static_cast<uint32_t>(data[0]) | static_cast<uint32_t>(data[1]) << 8 | static_cast<uint32_t>(data[2]) << 16 | static_cast<uint32_t>(data[3]) << 24;
    }

    namespace
    {
        class PassMeter
        {
        public:
            PassMeter(Progress *progress, uint32_t length, uint32_t share): _progress(progress), _length(length), _share(share) {}

            void add(uint32_t count)
            {
                _read = std::min<uint64_t>(_read + count, _length);
                report(static_cast<uint32_t>(_read * _share / _length));
            }
            void finish() { report(_share); }

        private:
            void report(uint32_t now)
            {
                if (_progress != nullptr)
                    _progress->addBytes(now - _reported);
                _reported = now;
            }

            Progress    *_progress;
            uint64_t    _read = 0;
            uint32_t    _length, _share, _reported = 0;
        };
    }

    static FirmError checkSections(ByteSource &source, uint32_t size, PassMeter &meter)
    {
        std::array<uint8_t, kMinFirmSize>   header;
        std::array<uint8_t, kChunk>         buffer;
        int                                 sections = 0;

        if (!source.read(0, header.data(), header.size()))
            return FirmError::Unreadable;
        if (std::memcmp(header.data(), "FIRM", 4) != 0 || word(&header[0x0C]) == 0)
            return FirmError::BadHeader;
        for (size_t i = 0; i < 4; i++)
        {
            const uint8_t   *section = &header[0x40 + i * 0x30];
            uint32_t        offset = word(section), left = word(section + 8);
            Sha256          hash;

            if (left == 0)
                continue;
            if (offset < kMinFirmSize || offset > size || left > size - offset)
                return FirmError::BadSection;
            while (left > 0)
            {
                const uint32_t part = std::min<uint32_t>(left, kChunk);

                if (!source.read(offset, buffer.data(), part))
                    return FirmError::Unreadable;
                hash.update(buffer.data(), part);
                meter.add(part);
                offset += part;
                left -= part;
            }
            if (std::memcmp(hash.finish().data(), section + 0x10, 32) != 0)
                return FirmError::BadHash;
            sections++;
        }
        return sections == 0 ? FirmError::BadSection : FirmError::None;
    }

    FirmInfo inspectFirm(ByteSource &source, Progress *progress)
    {
        std::array<uint8_t, kChunk + kOverlap>  buffer;
        FirmInfo                                info;
        Sha256                                  hash;
        size_t                                  kept = 0;
        bool                                    hasName = false;

        info.size = source.size();
        info.error = FirmError::BadSize;
        if (info.size < kMinFirmSize || info.size > kMaxFirmSize)
            return info;

        PassMeter sections(progress, info.size, info.size / 2), whole(progress, info.size, info.size - info.size / 2);

        info.error = checkSections(source, info.size, sections);
        if (info.error != FirmError::None)
            return info;
        sections.finish();

        for (uint32_t offset = 0; offset < info.size;)
        {
            const uint32_t part = std::min<uint32_t>(info.size - offset, kChunk);

            if (!source.read(offset, buffer.data() + kept, part))
            {
                info.error = FirmError::Unreadable;
                return info;
            }
            hash.update(buffer.data() + kept, part);
            whole.add(part);
            offset += part;

            const size_t            filled = kept + part;
            const bool              isLast = offset == info.size;
            const std::string_view  text(reinterpret_cast<const char *>(buffer.data()), filled);

            hasName = hasName || text.find(kName) != std::string_view::npos;
            if (info.version.empty())
                info.version = findVersion(text, isLast ? filled : filled - std::min(filled, kOverlap));
            kept = std::min(filled, kOverlap);
            std::memmove(buffer.data(), buffer.data() + filled - kept, kept);
        }
        info.sha256 = hexText(hash.finish());
        if (!hasName || info.version.empty())
            info.error = FirmError::NotLuma;
        return info;
    }

    FirmInfo inspectFirm(FileSystem &fs, const std::string &path)
    {
        FirmInfo info;

        switch (fs.type(path))
        {
            case EntryType::None:   return info;
            case EntryType::File:   break;
            default:
                info.error = FirmError::Unreadable;
                return info;
        }

        const std::unique_ptr<ByteSource> source = fs.open(path);

        if (source)
            return inspectFirm(*source, &fs.progress());
        info.error = FirmError::Unreadable;
        return info;
    }

    bool isRelease(const FirmInfo &firm, const LumaRelease &release)
    {
        return release.isValid() && firm.error == FirmError::None && firm.size == release.size && firm.sha256 == release.sha256 && firm.version == release.version;
    }

    bool RunningLuma::isFromSd() const { return isSdMode && toLowerAscii(path) == "sdmc:/boot.firm"; }

    std::string RunningLuma::version() const
    {
        if (isFork() && !revision.empty())
            return revision;

        std::string text = "v" + std::to_string(system >> 24) + "." + std::to_string((system >> 16) & 0xFF);

        if (((system >> 8) & 0xFF) != 0)
            text += "." + std::to_string((system >> 8) & 0xFF);
        return text;
    }

    bool isNewerThanRunning(const LumaRelease &release, const RunningLuma &running)
    {
        LumaVersion next, now;

        return running.isFork() && parseLumaVersion(release.version, next) && parseLumaVersion(running.version(), now) && compareLuma(next, now) > 0;
    }

    bool isBatterySafe(const Battery &battery, bool allowUnknown)
    {
        return battery.percent < 0 ? allowUnknown : battery.percent >= kSafeBattery || battery.charging;
    }

    LumaPlan planLuma(const RunningLuma &running, const FirmInfo &sd, const LumaRelease &release, bool hasSpace,
                      const Battery &battery, bool allowUnknownBattery)
    {
        if (!running.isLuma())
            return LumaPlan::NoLuma;
        if (running.fork == ForkState::Unknown)
            return LumaPlan::Unknown;
        if (!running.isFromSd())
            return LumaPlan::NotFromSd;
        switch (sd.error)
        {
            case FirmError::None:       break;
            case FirmError::Missing:    return LumaPlan::NoFirm;
            case FirmError::NotLuma:    return LumaPlan::NotLumaFirm;
            default:                    return LumaPlan::BadFirm;
        }
        if (sd.isFork() && (!running.isFork() || (!running.revision.empty() && plainRevision(running.revision) != plainRevision(sd.version))))
            return LumaPlan::Restart;

        LumaVersion next, now;

        if (!parseLumaVersion(release.version, next))
            return LumaPlan::NoRelease;
        if (sd.isFork() && (!parseLumaVersion(sd.version, now) || compareLuma(next, now) <= 0))
            return LumaPlan::UpToDate;
        if (running.isFork() && !running.revision.empty() && (!parseLumaVersion(running.revision, now) || compareLuma(next, now) < 0))
            return LumaPlan::UpToDate;
        if (!hasSpace)
            return LumaPlan::NoSpace;
        if (!isBatterySafe(battery, allowUnknownBattery))
            return battery.percent < 0 ? LumaPlan::UnknownBattery : LumaPlan::LowBattery;
        return sd.isFork() ? LumaPlan::Update : LumaPlan::Install;
    }

    bool isOlderBase(const LumaRelease &release, const RunningLuma &running, const FirmInfo &sd)
    {
        LumaVersion next;

        if (!parseLumaVersion(release.version, next))
            return false;
        for (const std::string &text : { running.version(), sd.version })
        {
            LumaVersion now;

            if (parseLumaVersion(text, now) && !now.isFork && compareBase(next, now) < 0)
                return true;
        }
        return false;
    }

    std::string pickBackup(FileSystem &fs, const std::string &boot)
    {
        for (int i = 1; i <= kMaxBackups; i++)
        {
            const std::string   path = boot + ".bak" + (i == 1 ? std::string() : std::to_string(i));
            const EntryType     type = fs.type(path);

            if (type == EntryType::None)
                return path;
            if (type == EntryType::Error)
                break;
        }
        return std::string();
    }

    static bool isSameFirm(FileSystem &fs, const std::string &path, const std::string &sha256)
    {
        const FirmInfo info = inspectFirm(fs, path);

        return info.error == FirmError::None && info.sha256 == sha256;
    }

    bool restoreFirm(FileSystem &fs, const FirmPaths &paths, const std::string &backup, const std::string &originalSha256)
    {
        fs.progress().begin(Str::LumaRestoring, Unit::None);
        for (int i = 0; i < kRestoreTries; i++)
        {
            if (isSameFirm(fs, paths.boot, originalSha256))
                return true;
            if (!isSameFirm(fs, backup, originalSha256))
                continue;
            if (fs.type(paths.boot) == EntryType::File && !fs.rename(paths.boot, paths.temp))
                fs.remove(paths.boot);
            if (fs.type(paths.boot) == EntryType::None)
                fs.rename(backup, paths.boot);
        }
        return isSameFirm(fs, paths.boot, originalSha256);
    }

    SwapResult swapFirm(FileSystem &fs, const FirmPaths &paths, const LumaRelease &release, const std::string &originalSha256)
    {
        SwapResult  result;
        uint32_t    originalSize = 0;

        fs.size(paths.boot, originalSize);
        fs.progress().begin(Str::LumaReplacing, Unit::Bytes, release.size * 2 + originalSize);
        if (!isRelease(inspectFirm(fs, paths.temp), release))
            return result;
        result.status = SwapStatus::OriginalChanged;
        if (!isSameFirm(fs, paths.boot, originalSha256))
            return result;
        result.status = SwapStatus::NoBackupName;
        result.backup = pickBackup(fs, paths.boot);
        if (result.backup.empty())
            return result;

        if (fs.rename(paths.boot, result.backup) && fs.rename(paths.temp, paths.boot) && isRelease(inspectFirm(fs, paths.boot), release))
            result.status = SwapStatus::Ok;
        else
            result.status = restoreFirm(fs, paths, result.backup, originalSha256) ? SwapStatus::Restored : SwapStatus::RestoreFailed;
        return result;
    }
}
