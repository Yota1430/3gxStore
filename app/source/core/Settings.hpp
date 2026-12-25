#pragma once
#include "core/FileSystem.hpp"
#include "core/Strings.hpp"

#include <cstddef>
#include <string>

namespace core
{
    struct Settings
    {
        size_t      theme = 0;
        Language    language = Language::English;
        bool        updatesApp = true;
        bool        updatesCatalog = true;
        std::string repliesSeen = {};
    };

    Settings    loadSettings(FileSystem &fs, const std::string &path, Language systemLanguage);
    bool        saveSettings(FileSystem &fs, const std::string &path, const Settings &settings);
}
