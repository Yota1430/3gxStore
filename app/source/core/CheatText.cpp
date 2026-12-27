#include "core/CheatText.hpp"
#include "core/PluginFile.hpp"
#include "core/SafePath.hpp"
#include "core/Text.hpp"

#include <algorithm>
#include <cstring>

namespace core
{
    static constexpr std::string_view   kBom = "\xEF\xBB\xBF";
    static constexpr std::string_view   kWideTilde = "\xEF\xBD\x9E", kWaveDash = "\xE3\x80\x9C";
    static constexpr std::string_view   kStampShape = "0000-00-00_000000";
    static constexpr std::string_view   kExtension = ".txt";
    static constexpr size_t             kColorSize = 9;
    static constexpr size_t             kRosalinaSize = 32768, kRosalinaCode = 56, kRosalinaLine = 8;
    static constexpr uint32_t           kMaxNumber = 9999;
    static constexpr size_t             kMaxBaseName = 60, kMaxRecord = 1024;
    static constexpr size_t             kMinAddress = 6;

    static bool isDigit(char c) { return c >= '0' && c <= '9'; }
    static bool isHex(char c) { return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
    static bool isBlank(char c) { return c == ' ' || c == '\t'; }

    static bool startsWith(std::string_view text, std::string_view head) { return text.substr(0, head.size()) == head; }

    static std::string_view withoutBom(std::string_view text)
    {
        return startsWith(text, kBom) ? text.substr(kBom.size()) : text;
    }

    static std::string_view trim(std::string_view text)
    {
        while (!text.empty() && isBlank(text.front()))
            text.remove_prefix(1);
        while (!text.empty() && isBlank(text.back()))
            text.remove_suffix(1);
        return text;
    }

    static bool nextLine(std::string_view text, size_t &pos, std::string_view &line)
    {
        if (pos >= text.size())
            return false;

        const size_t end = std::min(text.find('\n', pos), text.size());

        line = text.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        pos = end + 1;
        return true;
    }

    static bool isHexWord(std::string_view text)
    {
        return text.size() >= 8 && std::all_of(text.begin(), text.begin() + 8, isHex);
    }

    static bool isCodeLine(std::string_view line)
    {
        if (!isHexWord(line) || line.size() < 17 || !isBlank(line[8]))
            return false;
        line = trim(line.substr(8));
        if (!isHexWord(line))
            return false;
        line = trim(line.substr(8));
        return line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '/';
    }

    namespace
    {
        enum class LineKind { Blank, Code, Name, FolderStart, FolderEnd, Note };

        class LineReader
        {
        public:
            explicit LineReader(std::string_view text): _text(withoutBom(text)) {}

            bool next(LineKind &kind, std::string_view &line)
            {
                if (!nextLine(_text, _pos, line))
                    return false;
                line = trim(line);
                if (_pos <= _noteEnd)
                {
                    kind = LineKind::Note;
                    if (_pos == _noteEnd)
                        line.remove_suffix(1);
                }
                else if (line.empty())
                    kind = LineKind::Blank;
                else if (isCodeLine(line))
                    kind = LineKind::Code;
                else if (line == "[--]")
                    kind = LineKind::FolderEnd;
                else if (startsWith(line, "[++"))
                    kind = LineKind::FolderStart;
                else if (line.size() >= 2 && line.front() == '[' && line.back() == ']')
                    kind = LineKind::Name;
                else
                {
                    kind = LineKind::Note;
                    if (line.front() == '{')
                        openNote(line);
                }
                return true;
            }

        private:
            void openNote(std::string_view &line)
            {
                line.remove_prefix(1);
                if (!line.empty() && line.back() == '}')
                    line.remove_suffix(1);
                else if (_pos >= _searched)
                    findNoteEnd();
            }

            void findNoteEnd()
            {
                std::string_view line;

                for (size_t pos = _pos; nextLine(_text, pos, line);)
                {
                    line = trim(line);
                    if (isCodeLine(line) || (!line.empty() && line.front() == '{'))
                    {
                        _searched = pos;
                        return;
                    }
                    if (!line.empty() && line.back() == '}')
                    {
                        _noteEnd = pos;
                        return;
                    }
                }
                _searched = SIZE_MAX;
            }

            std::string_view    _text;
            size_t              _pos = 0, _noteEnd = 0, _searched = 0;
        };
    }

    static bool isColor(std::string_view text)
    {
        return text.size() >= kColorSize && text[0] == '~' && text[1] == '#' && text[8] == '~'
            && std::all_of(text.begin() + 2, text.begin() + 8, isHex);
    }

    static std::string displayText(std::string_view text, bool isNote)
    {
        std::string plain;

        plain.reserve(text.size());
        for (size_t i = 0; i < text.size();)
        {
            if (isColor(text.substr(i, kColorSize)))
                i += kColorSize;
            else if (isNote && text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n')
            {
                plain += '\n';
                i += 2;
            }
            else if (startsWith(text.substr(i), kWideTilde) || startsWith(text.substr(i), kWaveDash))
            {
                plain += '~';
                i += kWideTilde.size();
            }
            else
                plain += text[i++];
        }
        plain = cleanText(plain, SIZE_MAX, isNote);

        const size_t first = plain.find_first_not_of(" \n");

        if (first == std::string::npos)
            return std::string();
        plain.erase(plain.find_last_not_of(" \n") + 1);
        plain.erase(0, first);
        return plain;
    }

    static std::string folderName(std::string_view line)
    {
        line.remove_prefix(3);
        if (!line.empty() && line.back() == ']')
            line.remove_suffix(1);
        if (line.size() >= 2 && line.substr(line.size() - 2) == "++")
            line.remove_suffix(2);
        return displayText(line, false);
    }

    bool isReadableCheats(std::string_view text)
    {
        return text.find('\0') == std::string_view::npos && isValidUtf8(text);
    }

    CheatSummary readCheats(std::string_view text)
    {
        CheatSummary        out;
        LineReader          reader(text);
        std::string_view    name, line;
        std::string         note, code;
        size_t              folder = 0;
        uint32_t            lines = 0;
        bool                inFolderHead = false;
        LineKind            kind;

        const auto finish = [&]()
        {
            if (lines > 0)
            {
                CheatCode added;

                added.name = displayText(name, false);
                added.note = displayText(note, true);
                added.text = std::move(code);
                added.folder = folder;
                added.lines = lines;
                out.lines += lines;
                out.folders[folder].codes++;
                out.folders[folder].rows.push_back({ false, out.codes.size() });
                out.codes.push_back(std::move(added));
            }
            else if (inFolderHead)
                out.folders[folder].note = displayText(note, true);
            name = std::string_view();
            note.clear();
            code.clear();
            inFolderHead = false;
            lines = 0;
        };

        while (reader.next(kind, line))
            switch (kind)
            {
                case LineKind::Code:
                    if (lines++ > 0)
                        code += '\n';
                    code += line;
                    break;
                case LineKind::Name:
                    finish();
                    name = line.substr(1, line.size() - 2);
                    break;
                case LineKind::FolderStart:
                    finish();
                    out.folders[folder].rows.push_back({ true, out.folders.size() });
                    out.folders.emplace_back();
                    out.folders.back().name = folderName(line);
                    out.folders.back().parent = folder;
                    folder = out.folders.size() - 1;
                    inFolderHead = true;
                    break;
                case LineKind::FolderEnd:
                    finish();
                    folder = out.folders[folder].parent;
                    break;
                case LineKind::Blank:
                case LineKind::Note:
                    if (!note.empty())
                        note += '\n';
                    note += line;
                    break;
            }
        finish();
        for (size_t i = out.folders.size() - 1; i > 0; i--)
            out.folders[out.folders[i].parent].codes += out.folders[i].codes;
        out.fitsRosalina = out.codes.size() * kRosalinaCode + out.lines * kRosalinaLine < kRosalinaSize;
        return out;
    }

    std::vector<CheatRow> folderRows(const CheatSummary &cheats, size_t folder)
    {
        std::vector<CheatRow> out;

        for (const CheatRow &row : cheats.folders[folder].rows)
            if (!row.isFolder || cheats.folders[row.index].codes > 0)
                out.push_back(row);
        return out;
    }

    std::vector<size_t> folderPath(const CheatSummary &cheats, size_t folder)
    {
        std::vector<size_t> out;

        for (; folder != 0; folder = cheats.folders[folder].parent)
            out.push_back(folder);
        std::reverse(out.begin(), out.end());
        return out;
    }

    static std::string compactCode(std::string_view text)
    {
        std::string out;

        out.reserve(text.size());
        for (char c : text)
            if (!isBlank(c))
                out += c >= 'a' && c <= 'f' ? static_cast<char>(c - 'a' + 'A') : c;
        return out;
    }

    std::vector<CheatRow> searchCheats(const CheatSummary &cheats, std::string_view query)
    {
        std::vector<CheatRow>   out;
        const std::string       needle = foldForSearch(query), address = compactCode(query);
        const bool              isAddress = address.size() >= kMinAddress && std::all_of(address.begin(), address.end(), isHex);

        if (needle.empty())
            return out;
        for (size_t i = 1; i < cheats.folders.size(); i++)
            if (cheats.folders[i].codes > 0 && matchesFolded(foldForSearch(cheats.folders[i].name), needle))
                out.push_back({ true, i });
        for (size_t i = 0; i < cheats.codes.size(); i++)
        {
            const CheatCode &code = cheats.codes[i];

            if (matchesFolded(foldForSearch(code.name + '\n' + code.note), needle)
                || (isAddress && compactCode(code.text).find(address) != std::string::npos))
                out.push_back({ false, i });
        }
        return out;
    }

    static std::string_view withoutBlankEnds(std::string_view text)
    {
        std::string_view    line;
        size_t              begin = text.size(), end = text.size();

        for (size_t start = 0, pos = 0; nextLine(text, pos, line); start = pos)
            if (!trim(line).empty())
            {
                begin = std::min(begin, start);
                end = start + line.size();
            }
        return text.substr(begin, end - begin);
    }

    bool hasCheats(std::string_view current, std::string_view added)
    {
        std::string_view    first, line, wanted;
        size_t              rest = 0;

        current = withoutBom(current);
        added = withoutBlankEnds(withoutBom(added));
        if (!nextLine(added, rest, first))
            return true;
        for (size_t start = 0; nextLine(current, start, line);)
        {
            if (line != first)
                continue;

            bool same = true;

            for (size_t a = start, b = rest; same && nextLine(added, b, wanted);)
                same = nextLine(current, a, line) && line == wanted;
            if (same)
                return true;
        }
        return false;
    }

    std::string joinCheats(std::string_view current, std::string_view added)
    {
        const size_t            newline = current.find('\n');
        const std::string_view  eol = newline != std::string_view::npos && newline > 0 && current[newline - 1] == '\r' ? "\r\n" : "\n";
        LineReader              reader(current);
        std::string_view        line;
        LineKind                kind = LineKind::Blank;
        size_t                  open = 0;
        std::string             out;

        added = withoutBom(added);
        if (added.empty())
            return std::string(current);
        while (reader.next(kind, line))
        {
            if (kind == LineKind::FolderStart)
                open++;
            else if (kind == LineKind::FolderEnd && open > 0)
                open--;
        }

        out.reserve(current.size() + added.size() + (open + 2) * 6);
        out += current;
        if (!withoutBom(current).empty())
        {
            if (current.back() != '\n')
                out += eol;
            for (size_t i = 0; i < open; i++)
            {
                out += "[--]";
                out += eol;
            }
            if (open > 0 || kind != LineKind::Blank)
                out += eol;
        }
        out += added;
        return out;
    }

    static bool isStamp(std::string_view text)
    {
        if (text.size() != kStampShape.size())
            return false;
        for (size_t i = 0; i < text.size(); i++)
            if (kStampShape[i] == '0' ? !isDigit(text[i]) : text[i] != kStampShape[i])
                return false;
        return true;
    }

    static bool splitStamp(std::string_view name, std::string_view &stamp, uint32_t &number)
    {
        const size_t size = kStampShape.size();

        if (!isStamp(name.substr(0, size)))
            return false;
        stamp = name.substr(0, size);
        name.remove_prefix(size);
        number = 1;
        if (name.empty())
            return true;
        if (name.size() < 2 || name.size() > 5 || name[0] != '-' || name[1] == '0')
            return false;
        number = 0;
        for (char c : name.substr(1))
        {
            if (!isDigit(c))
                return false;
            number = number * 10 + static_cast<uint32_t>(c - '0');
        }
        return number >= 2;
    }

    bool isCheatStamp(std::string_view name)
    {
        std::string_view    stamp;
        uint32_t            number = 0;

        return splitStamp(name, stamp, number);
    }

    std::string cheatBaseName(std::string_view title)
    {
        std::string out = cleanText(title, kMaxBaseName);

        for (size_t i = 0; i < out.size(); i++)
            if (std::strchr("\\/:*?\"<>|{}", out[i]) != nullptr)
                out[i] = '_';
            else if (out[i] == '~' && i + 1 < out.size() && isDigit(out[i + 1]))
                out[i] = '-';
        while (!out.empty() && (out.back() == '.' || out.back() == ' '))
            out.pop_back();
        out.erase(0, out.find_first_not_of(". "));
        return checkBaseName(out) == NameError::None ? out : std::string();
    }

    static bool isTextName(std::string_view name)
    {
        return name.size() > kExtension.size() && toLowerAscii(name.substr(name.size() - kExtension.size())) == kExtension;
    }

    static bool comesFirst(const CheatBackup &a, const CheatBackup &b)
    {
        std::string_view    stampA, stampB;
        uint32_t            numberA = 0, numberB = 0;
        const bool          datedA = splitStamp(a.name, stampA, numberA), datedB = splitStamp(b.name, stampB, numberB);

        if (datedA != datedB)
            return !datedA;
        if (!datedA)
            return foldCase(a.name) < foldCase(b.name);
        return stampA != stampB ? stampA > stampB : numberA > numberB;
    }

    CheatStore::CheatStore(FileSystem &fs, CheatPaths paths): _fs(fs), _paths(std::move(paths)) {}

    std::string CheatStore::target(const std::string &titleId) const { return _paths.cheats + "/" + normalizeTitleId(titleId) + ".txt"; }
    std::string CheatStore::folderOf(const std::string &titleId) const { return _paths.backups + "/" + normalizeTitleId(titleId); }
    std::string CheatStore::recordOf(const std::string &titleId) const { return folderOf(titleId) + "/current.name"; }

    std::string CheatStore::stored(const std::string &titleId, const std::string &name) const
    {
        return folderOf(titleId) + "/" + name + std::string(kExtension);
    }

    CheatStatus CheatStore::read(const std::string &path, std::string &out)
    {
        const EntryType type = _fs.type(path);
        uint32_t        size = 0;

        out.clear();
        if (type == EntryType::None)
            return CheatStatus::Missing;
        if (type != EntryType::File || !_fs.size(path, size))
            return CheatStatus::ReadFailed;
        if (size > kMaxCheatSize)
            return CheatStatus::TooLarge;
        if (_fs.readText(path, out, kMaxCheatSize))
            return CheatStatus::Ok;
        out.clear();
        return CheatStatus::ReadFailed;
    }

    CheatStatus CheatStore::load(const std::string &titleId, CheatFile &out)
    {
        out = CheatFile();
        if (!isTitleId(titleId))
            return CheatStatus::ReadFailed;

        const CheatStatus status = read(target(titleId), out.text);

        out.exists = status != CheatStatus::Missing;
        return out.exists ? status : CheatStatus::Ok;
    }

    CheatStatus CheatStore::list(const std::string &titleId, std::vector<CheatBackup> &out)
    {
        out.clear();
        if (!isTitleId(titleId))
            return CheatStatus::ReadFailed;

        const std::string   folder = folderOf(titleId);
        const EntryType     type = _fs.type(folder);

        if (type == EntryType::None)
            return CheatStatus::Ok;

        const bool ok = type == EntryType::Directory && _fs.walk(folder, [&](const std::string &name, bool isDirectory)
        {
            const std::string base = isTextName(name) ? name.substr(0, name.size() - kExtension.size()) : std::string();

            if (!isDirectory && !base.empty() && checkBaseName(base) == NameError::None)
            {
                out.emplace_back();
                out.back().name = base;
            }
            return true;
        });

        if (!ok)
        {
            out.clear();
            return CheatStatus::ReadFailed;
        }
        for (CheatBackup &backup : out)
            if (!_fs.size(stored(titleId, backup.name), backup.size))
                backup.size = 0;
        std::sort(out.begin(), out.end(), comesFirst);
        return CheatStatus::Ok;
    }

    CheatStatus CheatStore::games(std::vector<CheatGame> &out)
    {
        std::vector<std::string>    folders;
        std::vector<CheatBackup>    backups;
        bool                        ok = true;

        out.clear();
        if (_fs.type(_paths.cheats) != EntryType::None)
            ok = _fs.walk(_paths.cheats, [&](const std::string &name, bool isDirectory)
            {
                if (!isDirectory && isTextName(name) && isTitleId(name.substr(0, name.size() - kExtension.size())))
                    out.push_back({ normalizeTitleId(name.substr(0, name.size() - kExtension.size())), 1 });
                return true;
            });
        if (_fs.type(_paths.backups) != EntryType::None)
            ok = _fs.walk(_paths.backups, [&](const std::string &name, bool isDirectory)
            {
                if (isDirectory && isTitleId(name))
                    folders.push_back(normalizeTitleId(name));
                return true;
            }) && ok;
        for (const std::string &titleId : folders)
        {
            ok = list(titleId, backups) == CheatStatus::Ok && ok;
            if (backups.empty())
                continue;

            const auto found = std::find_if(out.begin(), out.end(), [&](const CheatGame &game) { return game.titleId == titleId; });

            if (found != out.end())
                found->count += backups.size();
            else
                out.push_back({ titleId, backups.size() });
        }
        return ok ? CheatStatus::Ok : CheatStatus::ReadFailed;
    }

    CheatStatus CheatStore::loadBackup(const std::string &titleId, const std::string &name, std::string &out)
    {
        out.clear();
        if (!isTitleId(titleId) || checkBaseName(name) != NameError::None)
            return CheatStatus::ReadFailed;
        return read(stored(titleId, name), out);
    }

    std::string CheatStore::recordedName(const std::string &titleId)
    {
        std::string name;

        if (!isTitleId(titleId) || _fs.type(recordOf(titleId)) != EntryType::File || !_fs.readText(recordOf(titleId), name, kMaxRecord)
            || name.empty() || checkBaseName(name) != NameError::None)
            return std::string();
        return name;
    }

    std::string CheatStore::currentName(const std::string &titleId)
    {
        return isTitleId(titleId) && _fs.type(target(titleId)) == EntryType::File ? recordedName(titleId) : std::string();
    }

    CheatStatus CheatStore::checkName(const std::string &titleId, const std::string &name)
    {
        if (!isTitleId(titleId) || name.empty() || checkBaseName(name) != NameError::None)
            return CheatStatus::BadName;
        return _fs.type(stored(titleId, name)) == EntryType::None ? CheatStatus::Ok : CheatStatus::NameTaken;
    }

    bool CheatStore::record(const std::string &titleId, const std::string &name)
    {
        const std::string path = recordOf(titleId);

        if (name.empty())
            return dropFile(path);
        return ensureDir(folderOf(titleId)) && dropFile(path) && _fs.writeText(path, name) && holds(path, name);
    }

    bool CheatStore::swapIn(const std::string &titleId, const std::string &from, const std::string &kept, const std::string &name, bool &restored)
    {
        const std::string   path = target(titleId);
        const std::string   before = recordedName(titleId);

        restored = true;
        if (!kept.empty() && !_fs.rename(path, kept))
            return false;
        if ((before == name || record(titleId, name)) && _fs.rename(from, path))
            return true;
        restored = kept.empty() || _fs.rename(kept, path);
        if (before != name)
            record(titleId, before);
        return false;
    }

    CheatStatus CheatStore::write(const std::string &titleId, const std::string &text, const std::string &stamp, const CheatNames &names)
    {
        if (!isTitleId(titleId) || !isStamp(stamp))
            return CheatStatus::WriteFailed;
        if ((!names.kept.empty() && checkBaseName(names.kept) != NameError::None) || (!names.written.empty() && checkBaseName(names.written) != NameError::None))
            return CheatStatus::BadName;
        if (text.size() > kMaxCheatSize)
            return CheatStatus::TooLarge;

        const std::string   path = target(titleId);
        const std::string   fresh = _paths.backups + "/new.part";
        const EntryType     current = _fs.type(path);
        Place               place;
        bool                restored = true;

        if (current != EntryType::File && current != EntryType::None)
            return CheatStatus::WriteFailed;
        if (current == EntryType::File && holds(path, text))
            return recordedName(titleId) == names.written || record(titleId, names.written) ? CheatStatus::Ok : CheatStatus::WriteFailed;
        if (!ensureDir(_paths.backups) || !ensureDir(_paths.cheats) || !dropFile(fresh))
            return CheatStatus::WriteFailed;
        if (!_fs.writeText(fresh, text) || !holds(fresh, text))
        {
            dropFile(fresh);
            return CheatStatus::WriteFailed;
        }

        if (current == EntryType::File)
        {
            bool ok = names.kept.empty() ? choosePlace(titleId, stamp, place) : freePlace(titleId, names.kept, place.path);

            if (ok && place.kept)
            {
                place.path = _paths.backups + "/old.part";
                ok = dropFile(place.path);
            }
            if (!ok)
            {
                dropFile(fresh);
                return CheatStatus::WriteFailed;
            }
        }
        if (!swapIn(titleId, fresh, place.path, names.written, restored))
        {
            dropFile(fresh);
            return restored ? CheatStatus::WriteFailed : CheatStatus::RestoreFailed;
        }
        if (place.kept)
            dropFile(place.path);
        return CheatStatus::Ok;
    }

    CheatStatus CheatStore::enable(const std::string &titleId, const std::string &name, const std::string &stamp)
    {
        if (!isTitleId(titleId) || !isStamp(stamp) || checkBaseName(name) != NameError::None)
            return CheatStatus::WriteFailed;

        const std::string   from = stored(titleId, name);
        const EntryType     type = _fs.type(from), current = _fs.type(target(titleId));
        const std::string   old = recordedName(titleId);
        std::string         kept;
        bool                restored = true;

        if (type == EntryType::None)
            return CheatStatus::Missing;
        if (type != EntryType::File || (current != EntryType::File && current != EntryType::None) || !ensureDir(_paths.cheats))
            return CheatStatus::WriteFailed;
        if (current == EntryType::File && !freePlace(titleId, old.empty() ? stamp : old, kept))
            return CheatStatus::WriteFailed;
        if (swapIn(titleId, from, kept, name, restored))
            return CheatStatus::Ok;
        return restored ? CheatStatus::WriteFailed : CheatStatus::RestoreFailed;
    }

    CheatStatus CheatStore::disable(const std::string &titleId, const std::string &stamp)
    {
        if (!isTitleId(titleId) || !isStamp(stamp))
            return CheatStatus::WriteFailed;

        const std::string   path = target(titleId), old = recordedName(titleId);
        const EntryType     current = _fs.type(path);
        std::string         kept;

        if (current == EntryType::None)
            return CheatStatus::Missing;
        if (current != EntryType::File || !freePlace(titleId, old.empty() ? stamp : old, kept) || !_fs.rename(path, kept))
            return CheatStatus::WriteFailed;
        record(titleId, std::string());
        return CheatStatus::Ok;
    }

    CheatStatus CheatStore::renameCurrent(const std::string &titleId, const std::string &to)
    {
        const CheatStatus status = checkName(titleId, to);

        if (status != CheatStatus::Ok)
            return status;
        if (_fs.type(target(titleId)) != EntryType::File)
            return CheatStatus::Missing;
        return record(titleId, to) ? CheatStatus::Ok : CheatStatus::WriteFailed;
    }

    CheatStatus CheatStore::rename(const std::string &titleId, const std::string &name, const std::string &to)
    {
        const CheatStatus status = checkName(titleId, to);

        if (status != CheatStatus::Ok)
            return status;
        if (checkBaseName(name) != NameError::None || _fs.type(stored(titleId, name)) != EntryType::File)
            return CheatStatus::Missing;
        if (foldCase(currentName(titleId)) == foldCase(to))
            return CheatStatus::NameTaken;
        return _fs.rename(stored(titleId, name), stored(titleId, to)) ? CheatStatus::Ok : CheatStatus::WriteFailed;
    }

    CheatStatus CheatStore::removeCurrent(const std::string &titleId)
    {
        if (!isTitleId(titleId))
            return CheatStatus::WriteFailed;

        const EntryType current = _fs.type(target(titleId));

        if (current == EntryType::None)
            return CheatStatus::Missing;
        if (current != EntryType::File || !_fs.remove(target(titleId)))
            return CheatStatus::WriteFailed;
        record(titleId, std::string());
        return CheatStatus::Ok;
    }

    CheatStatus CheatStore::remove(const std::string &titleId, const std::string &name)
    {
        if (!isTitleId(titleId) || checkBaseName(name) != NameError::None)
            return CheatStatus::WriteFailed;

        const EntryType type = _fs.type(stored(titleId, name));

        if (type == EntryType::None)
            return CheatStatus::Missing;
        return type == EntryType::File && _fs.remove(stored(titleId, name)) ? CheatStatus::Ok : CheatStatus::WriteFailed;
    }

    bool CheatStore::freePlace(const std::string &titleId, const std::string &name, std::string &out)
    {
        if (!ensureDir(folderOf(titleId)))
            return false;
        for (uint32_t number = 1; number <= kMaxNumber; number++)
        {
            out = stored(titleId, number == 1 ? name : name + (isStamp(name) ? "-" + std::to_string(number) : " (" + std::to_string(number) + ")"));

            const EntryType type = _fs.type(out);

            if (type == EntryType::None)
                return true;
            if (type == EntryType::Error)
                return false;
        }
        return false;
    }

    bool CheatStore::choosePlace(const std::string &titleId, const std::string &stamp, Place &out)
    {
        const std::string           path = target(titleId);
        const std::string           folder = folderOf(titleId);
        std::vector<CheatBackup>    backups;
        std::string                 wanted, sha256;
        uint32_t                    size = 0, hashed = 0, number = 1;

        out = Place();
        if (!ensureDir(folder) || list(titleId, backups) != CheatStatus::Ok)
            return false;

        bool comparable = _fs.size(path, size);

        for (const CheatBackup &backup : backups)
        {
            std::string_view    usedStamp;
            uint32_t            used = 0;

            if (splitStamp(backup.name, usedStamp, used) && usedStamp == stamp)
                number = std::max(number, used + 1);
            if (!comparable || backup.size != size)
                continue;
            if (wanted.empty())
                comparable = _fs.hash(path, wanted, hashed) && hashed == size;
            if (comparable && _fs.hash(stored(titleId, backup.name), sha256, hashed) && hashed == size && sha256 == wanted)
            {
                out.kept = true;
                return true;
            }
        }

        for (; number <= kMaxNumber; number++)
        {
            out.path = stored(titleId, stamp + (number == 1 ? std::string() : "-" + std::to_string(number)));

            const EntryType type = _fs.type(out.path);

            if (type == EntryType::None)
                return true;
            if (type == EntryType::Error)
                return false;
        }
        return false;
    }

    bool CheatStore::holds(const std::string &path, const std::string &text)
    {
        constexpr size_t                    kBufferSize = 16 * 1024;
        const std::unique_ptr<ByteSource>   source = _fs.open(path);

        if (!source || source->size() != text.size())
            return false;

        std::string buffer(std::min(kBufferSize, text.size()), '\0');

        for (size_t pos = 0; pos < text.size(); pos += buffer.size())
        {
            const size_t count = std::min(buffer.size(), text.size() - pos);

            if (!source->read(static_cast<uint32_t>(pos), &buffer[0], count) || std::memcmp(buffer.data(), text.data() + pos, count) != 0)
                return false;
        }
        return true;
    }

    bool CheatStore::dropFile(const std::string &path)
    {
        const EntryType type = _fs.type(path);

        return type == EntryType::None || (type == EntryType::File && _fs.remove(path));
    }

    bool CheatStore::ensureDir(const std::string &path)
    {
        const EntryType type = _fs.type(path);

        if (type != EntryType::None)
            return type == EntryType::Directory;

        const size_t slash = path.rfind('/');

        if (slash != std::string::npos && slash > 0 && path[slash - 1] != ':' && !ensureDir(path.substr(0, slash)))
            return false;
        return _fs.makeDir(path);
    }
}
