#pragma once
#include "core/FileSystem.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace core
{
    struct AppVersion
    {
        uint32_t major = 0, minor = 0, build = 0;
    };

    bool    parseAppVersion(std::string_view text, AppVersion &out);
    bool    isNewerApp(std::string_view next, std::string_view current);

    struct AppPackage
    {
        std::string url, sha256;
        uint32_t    size = 0;

        bool        isValid() const { return !url.empty(); }
    };

    struct AppRelease
    {
        std::string version, date;
        AppPackage  homebrew, title;

        const AppPackage &package(bool isHomebrew) const { return isHomebrew ? homebrew : title; }
    };

    bool    isAppPath(std::string_view path);
    bool    isHomebrewFile(FileSystem &fs, const std::string &path);

    struct AppPaths
    {
        std::string target;
        std::string temp = "sdmc:/3ds/3gxStore/tmp/app.part";
        std::string record = "sdmc:/3ds/3gxStore/update.json";
    };

    enum class AppSwapStatus { Ok, BadNewFile, BadTarget, Restored, RestoreFailed };

    struct AppSwapResult
    {
        AppSwapStatus   status = AppSwapStatus::BadTarget;
        std::string     backup;
    };

    AppSwapResult   swapApp(FileSystem &fs, const AppPaths &paths, const AppPackage &package);
    void            recoverApp(FileSystem &fs, const AppPaths &paths, std::string &running);
}
