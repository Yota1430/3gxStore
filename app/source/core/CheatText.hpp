#pragma once
#include "core/FileSystem.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace core
{
    constexpr size_t kMaxCheatSize = 4 * 1024 * 1024;

    struct CheatCode
    {
        std::string name, note, text;
        size_t      folder = 0;
        uint32_t    lines = 0;
    };

    struct CheatRow
    {
        bool    isFolder = false;
        size_t  index = 0;
    };

    struct CheatFolder
    {
        std::string             name, note;
        size_t                  parent = 0, codes = 0;
        std::vector<CheatRow>   rows;
    };

    struct CheatSummary
    {
        std::vector<CheatCode>      codes;
        std::vector<CheatFolder>    folders = std::vector<CheatFolder>(1);
        uint32_t                    lines = 0;
        bool                        fitsRosalina = true;
    };

    bool            isReadableCheats(std::string_view text);
    CheatSummary    readCheats(std::string_view text);

    std::vector<CheatRow>   folderRows(const CheatSummary &cheats, size_t folder);
    std::vector<size_t>     folderPath(const CheatSummary &cheats, size_t folder);
    std::vector<CheatRow>   searchCheats(const CheatSummary &cheats, std::string_view query);

    bool            hasCheats(std::string_view current, std::string_view added);
    std::string     joinCheats(std::string_view current, std::string_view added);

    struct CheatPaths
    {
        std::string cheats = "sdmc:/cheats";
        std::string backups = "sdmc:/3ds/3gxStore/cheats";
    };

    struct CheatBackup
    {
        std::string name;
        uint32_t    size = 0;
    };

    struct CheatGame
    {
        std::string titleId;
        size_t      count = 0;
    };

    struct CheatNames
    {
        std::string kept, written;
    };

    enum class CheatStatus { Ok, Missing, TooLarge, ReadFailed, WriteFailed, RestoreFailed, BadName, NameTaken };

    struct CheatFile
    {
        bool        exists = false;
        std::string text;
    };

    bool        isCheatStamp(std::string_view name);
    std::string cheatBaseName(std::string_view title);

    class CheatStore
    {
    public:
        CheatStore(FileSystem &fs, CheatPaths paths);

        std::string target(const std::string &titleId) const;
        std::string stored(const std::string &titleId, const std::string &name) const;

        CheatStatus games(std::vector<CheatGame> &out);
        CheatStatus load(const std::string &titleId, CheatFile &out);
        std::string currentName(const std::string &titleId);
        CheatStatus list(const std::string &titleId, std::vector<CheatBackup> &out);
        CheatStatus loadBackup(const std::string &titleId, const std::string &name, std::string &out);
        CheatStatus checkName(const std::string &titleId, const std::string &name);

        CheatStatus write(const std::string &titleId, const std::string &text, const std::string &stamp, const CheatNames &names = CheatNames());
        CheatStatus enable(const std::string &titleId, const std::string &name, const std::string &stamp);
        CheatStatus disable(const std::string &titleId, const std::string &stamp);
        CheatStatus renameCurrent(const std::string &titleId, const std::string &to);
        CheatStatus rename(const std::string &titleId, const std::string &name, const std::string &to);
        CheatStatus removeCurrent(const std::string &titleId);
        CheatStatus remove(const std::string &titleId, const std::string &name);

    private:
        struct Place
        {
            bool        kept = false;
            std::string path;
        };

        std::string folderOf(const std::string &titleId) const;
        CheatStatus read(const std::string &path, std::string &out);
        bool        choosePlace(const std::string &titleId, const std::string &stamp, Place &out);
        bool        freePlace(const std::string &titleId, const std::string &name, std::string &out);
        std::string recordOf(const std::string &titleId) const;
        std::string recordedName(const std::string &titleId);
        bool        record(const std::string &titleId, const std::string &name);
        bool        swapIn(const std::string &titleId, const std::string &from, const std::string &kept, const std::string &name, bool &restored);
        bool        holds(const std::string &path, const std::string &text);
        bool        dropFile(const std::string &path);
        bool        ensureDir(const std::string &path);

        FileSystem  &_fs;
        CheatPaths  _paths;
    };
}
