#pragma once
#include "core/FileSystem.hpp"
#include "core/Status.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace core
{
    constexpr uint32_t  kMinFirmSize = 0x200, kMaxFirmSize = 8 * 1024 * 1024;
    constexpr int       kSafeBattery = 20;

    struct LumaVersion
    {
        uint32_t    major = 0, minor = 0, build = 0, fork = 0;
        bool        isFork = false;
        bool        isModified = false;
    };

    bool        parseLumaVersion(std::string_view text, LumaVersion &out);
    int         compareBase(const LumaVersion &a, const LumaVersion &b);
    int         compareLuma(const LumaVersion &a, const LumaVersion &b);
    bool        isForkRelease(std::string_view text);
    bool        isForkText(std::string_view text);
    std::string plainRevision(std::string_view text);

    struct LumaRelease
    {
        std::string version, date, url, sha256;
        uint32_t    size = 0;

        bool        isValid() const { return !version.empty(); }
    };

    bool        isFirmUrl(std::string_view url, bool allowLocalHttp);

    enum class FirmError { None, Missing, Unreadable, BadSize, BadHeader, BadSection, BadHash, NotLuma };

    struct FirmInfo
    {
        FirmError   error = FirmError::Missing;
        std::string version, sha256;
        uint32_t    size = 0;

        bool        isFork() const { return isForkText(version); }
    };

    FirmInfo    inspectFirm(ByteSource &source, Progress *progress = nullptr);
    FirmInfo    inspectFirm(FileSystem &fs, const std::string &path);
    bool        isRelease(const FirmInfo &firm, const LumaRelease &release);

    enum class ForkState { Absent, Present, Unknown };

    enum class LoaderState { Unknown, Missing, Off, On };

    struct RunningLuma
    {
        uint32_t    system = 0;
        ForkState   fork = ForkState::Absent;
        LoaderState loader = LoaderState::Unknown;
        std::string revision;
        std::string path;
        bool        isSdMode = false;
        bool        canLoadOld = false;

        bool        isLuma() const { return system != 0; }
        bool        isFork() const { return fork == ForkState::Present; }
        bool        isFromSd() const;
        std::string version() const;
    };

    enum class LumaPlan
    {
        Install, Update, Restart, UpToDate,
        NoLuma, Unknown, NotFromSd, NoFirm, BadFirm, NotLumaFirm, NoRelease, NoSpace, LowBattery, UnknownBattery,
    };

    bool        isNewerThanRunning(const LumaRelease &release, const RunningLuma &running);
    bool        isBatterySafe(const Battery &battery, bool allowUnknown);
    LumaPlan    planLuma(const RunningLuma &running, const FirmInfo &sd, const LumaRelease &release, bool hasSpace,
                         const Battery &battery, bool allowUnknownBattery);
    bool        isOlderBase(const LumaRelease &release, const RunningLuma &running, const FirmInfo &sd);

    struct FirmPaths
    {
        std::string boot = "sdmc:/boot.firm";
        std::string temp = "sdmc:/3ds/3gxStore/tmp/luma.part";
    };

    enum class SwapStatus { Ok, BadNewFile, OriginalChanged, NoBackupName, Restored, RestoreFailed };

    struct SwapResult
    {
        SwapStatus  status = SwapStatus::BadNewFile;
        std::string backup;
    };

    std::string pickBackup(FileSystem &fs, const std::string &boot);
    bool        restoreFirm(FileSystem &fs, const FirmPaths &paths, const std::string &backup, const std::string &originalSha256);
    SwapResult  swapFirm(FileSystem &fs, const FirmPaths &paths, const LumaRelease &release, const std::string &originalSha256);
}
