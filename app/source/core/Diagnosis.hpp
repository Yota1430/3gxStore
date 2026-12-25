#pragma once
#include "core/FileSystem.hpp"
#include "core/Firmware.hpp"
#include "core/Strings.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace core
{
    enum class Trouble : uint8_t
    {
        Disabled, WrongPlace, OutsidePlugins, BadExtension, ShortName, NonAsciiName, Unreadable, NotPlugin, Damaged, OldFormat, NewFormat,
        EmulatorOnly, WrongGame, GameNotFound, SeveralEnabled, TooLarge,
    };

    struct PluginFacts
    {
        enum class Kind { Unreadable, NotPlugin, Damaged, Old, Current, Newer };

        Kind                    kind = Kind::Unreadable;
        bool                    isEmulatorOnly = false;
        bool                    isTooLarge = false;
        std::vector<uint32_t>   targets;
    };

    using TitleCheck = std::function<bool(uint64_t)>;

    PluginFacts             readPlugin(ByteSource &source);
    std::vector<Trouble>    diagnose(FileSystem &fs, const std::string &path, const std::string &pluginsFolder, const RunningLuma &luma, const TitleCheck &hasTitle);
    bool                    findLoaderTrouble(const RunningLuma &luma, Str &out);
    Str                     troubleText(Trouble trouble);
}
