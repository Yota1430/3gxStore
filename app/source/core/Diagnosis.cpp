#include "core/Diagnosis.hpp"
#include "core/PluginFile.hpp"
#include "core/Text.hpp"

#include <algorithm>
#include <array>

namespace core
{
    static constexpr uint32_t   kHeaderSize = 0x94, kMaxTargets = 256, kPluginHeader = 0x100;

    static bool readWords(ByteSource &source, uint32_t offset, std::vector<uint32_t> &words)
    {
        std::vector<uint8_t> bytes(words.size() * 4);

        if (offset > source.size() || bytes.size() > source.size() - offset || !source.read(offset, bytes.data(), bytes.size()))
            return false;
        for (size_t i = 0; i < words.size(); i++)
            words[i] = bytes[i * 4] | bytes[i * 4 + 1] << 8 | bytes[i * 4 + 2] << 16 | static_cast<uint32_t>(bytes[i * 4 + 3]) << 24;
        return true;
    }

    static bool readTargets(ByteSource &source, uint32_t count, uint32_t offset, std::vector<uint32_t> &targets)
    {
        if (count > kMaxTargets)
            return false;
        targets.resize(count);
        return count == 0 || readWords(source, offset, targets);
    }

    PluginFacts readPlugin(ByteSource &source)
    {
        static constexpr std::array<uint32_t, 4> kRegions = { 5 << 20, 2 << 20, 10 << 20, 5 << 20 };

        PluginFacts             facts;
        std::vector<uint32_t>   head(kHeaderSize / 4);
        const auto              word = [&head](uint32_t offset) { return head[offset / 4]; };

        if (source.size() < kHeaderSize)
        {
            facts.kind = PluginFacts::Kind::NotPlugin;
            return facts;
        }
        if (!readWords(source, 0, head))
            return facts;
        if (word(0) != 0x24584733)
        {
            facts.kind = PluginFacts::Kind::NotPlugin;
            return facts;
        }
        if (word(4) == 0x31303030)
        {
            const bool      isSplit = word(0x18) == word(0x10) + word(0x0C);
            const uint32_t  targets = (isSplit ? 0x34 : 0x14) + 0x20;

            facts.kind = PluginFacts::Kind::Old;
            if (!readTargets(source, word(targets), word(targets + 4), facts.targets))
                facts.targets.clear();
            return facts;
        }
        if (word(4) != 0x32303030 && word(4) != 0x33303030)
        {
            facts.kind = PluginFacts::Kind::Newer;
            return facts;
        }

        uint64_t    program = 0;
        bool        isWhole = word(0x64) != 0;

        for (uint32_t i = 0; i < 3; i++)
        {
            const uint64_t size = word(0x64 + i * 4);

            isWhole = isWhole && (size == 0 || word(0x58 + i * 4) + size <= source.size());
            program += size;
        }
        if (!isWhole || !readTargets(source, word(0x80), word(0x84), facts.targets))
        {
            facts.kind = PluginFacts::Kind::Damaged;
            return facts;
        }
        if (facts.targets.empty() && word(4) == 0x32303030 && word(0x0C) >= kHeaderSize)
        {
            std::vector<uint32_t> mark(2);

            if (readWords(source, word(0x0C), mark) && mark[0] == 0x54475459 && !readTargets(source, mark[1], word(0x0C) + 8, facts.targets))
                facts.targets.clear();
        }
        facts.kind = PluginFacts::Kind::Current;
        facts.isEmulatorOnly = (word(0x30) >> 4 & 3) == 1;
        facts.isTooLarge = kPluginHeader + program + source.size() > kRegions[word(0x30) >> 2 & 3];
        return facts;
    }

    static bool hasOtherEnabled(FileSystem &fs, const std::string &folder, const std::string &name)
    {
        std::vector<std::string> names;

        fs.list(folder, names);
        return std::any_of(names.begin(), names.end(), [&](const std::string &other)
        {
            PluginFileName file;

            return foldCase(other) != foldCase(name) && splitPluginPath(folder + "/" + other, file) && !file.isDisabled()
                && fs.type(folder + "/" + other) == EntryType::File;
        });
    }

    std::vector<Trouble> diagnose(FileSystem &fs, const std::string &path, const std::string &pluginsFolder, const RunningLuma &luma, const TitleCheck &hasTitle)
    {
        std::vector<Trouble>    troubles;
        PluginFileName          file;
        std::string             titleId;
        const auto              add = [&troubles](bool isFound, Trouble trouble) { if (isFound) troubles.push_back(trouble); };

        if (!splitPluginPath(path, file))
            return { Trouble::NotPlugin };

        const PluginPlace   place = placeOf(file, pluginsFolder, titleId);
        const std::string   name = file.base + file.extension;

        add(file.isDisabled(), Trouble::Disabled);
        add(place == PluginPlace::NotLoaded, Trouble::WrongPlace);
        add(place == PluginPlace::Outside, Trouble::OutsidePlugins);
        if (place == PluginPlace::Game)
        {
            add(file.extension != ".3gx", Trouble::BadExtension);
            add(name.size() <= 5, Trouble::ShortName);
            add(std::any_of(name.begin(), name.end(), [](char c) { return static_cast<uint8_t>(c) >= 0x80; }), Trouble::NonAsciiName);
        }

        const std::unique_ptr<ByteSource>   source = fs.open(path);
        const PluginFacts                   facts = source != nullptr ? readPlugin(*source) : PluginFacts();

        add(facts.kind == PluginFacts::Kind::Unreadable, Trouble::Unreadable);
        add(facts.kind == PluginFacts::Kind::NotPlugin, Trouble::NotPlugin);
        add(facts.kind == PluginFacts::Kind::Damaged, Trouble::Damaged);
        add(facts.kind == PluginFacts::Kind::Old && !luma.canLoadOld, Trouble::OldFormat);
        add(facts.kind == PluginFacts::Kind::Newer, Trouble::NewFormat);
        add(facts.isEmulatorOnly, Trouble::EmulatorOnly);
        add(facts.isTooLarge && !luma.isFork(), Trouble::TooLarge);
        if (place == PluginPlace::Game)
        {
            const uint64_t id = std::stoull(titleId, nullptr, 16);

            add(!facts.targets.empty() && std::find(facts.targets.begin(), facts.targets.end(), static_cast<uint32_t>(id)) == facts.targets.end(), Trouble::WrongGame);
            add(hasTitle && !hasTitle(id), Trouble::GameNotFound);
            add(luma.fork == ForkState::Absent && !file.isDisabled() && hasOtherEnabled(fs, file.folder, name), Trouble::SeveralEnabled);
        }
        return troubles;
    }

    bool findLoaderTrouble(const RunningLuma &luma, Str &out)
    {
        if (!luma.isLuma())
            out = Str::LumaNotRunning;
        else if (luma.loader == LoaderState::Missing)
            out = Str::LoaderMissing;
        else if (luma.loader == LoaderState::Off)
            out = Str::LoaderOff;
        else
            return false;
        return true;
    }

    Str troubleText(Trouble trouble)
    {
        switch (trouble)
        {
            case Trouble::Disabled:         return Str::TroubleDisabled;
            case Trouble::WrongPlace:       return Str::NotLoadedHere;
            case Trouble::OutsidePlugins:   return Str::NotInPlugins;
            case Trouble::BadExtension:     return Str::TroubleExtension;
            case Trouble::ShortName:        return Str::TroubleShortName;
            case Trouble::NonAsciiName:     return Str::TroubleLetters;
            case Trouble::Unreadable:       return Str::TroubleUnreadable;
            case Trouble::NotPlugin:        return Str::TroubleNotPlugin;
            case Trouble::Damaged:          return Str::TroubleDamaged;
            case Trouble::OldFormat:        return Str::OldFormat;
            case Trouble::NewFormat:        return Str::TroubleNewFormat;
            case Trouble::EmulatorOnly:     return Str::TroubleEmulator;
            case Trouble::WrongGame:        return Str::TroubleWrongGame;
            case Trouble::GameNotFound:     return Str::TroubleNoGame;
            case Trouble::SeveralEnabled:   return Str::TroubleSeveral;
            case Trouble::TooLarge:         return Str::TroubleTooLarge;
        }
        return Str::TroubleUnreadable;
    }
}
