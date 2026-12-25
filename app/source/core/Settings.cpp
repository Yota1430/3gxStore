#include "core/Settings.hpp"
#include "core/Json.hpp"
#include "core/Replies.hpp"
#include "core/Theme.hpp"

namespace core
{
    static const char *const kLanguageIds[kLanguageCount] = { "en", "ja" };

    static bool readSwitch(const Json &json) { return json.type() != Json::Type::Bool || json.boolean(); }

    Settings loadSettings(FileSystem &fs, const std::string &path, Language systemLanguage)
    {
        Settings settings;

        settings.language = systemLanguage;
        for (const std::string &candidate : { path, path + ".new" })
        {
            std::string text, error;
            Json        json;

            if (fs.type(candidate) != EntryType::File || !fs.readText(candidate, text, 4096) || !Json::parse(text, json, error) || !json.isObject())
                continue;
            for (size_t i = 0; i < kThemes.size(); i++)
                if (json["theme"].str() == kThemes[i].id)
                    settings.theme = i;
            for (size_t i = 0; i < kLanguageCount; i++)
                if (json["language"].str() == kLanguageIds[i])
                    settings.language = static_cast<Language>(i);
            settings.updatesApp = readSwitch(json["updateApp"]);
            settings.updatesCatalog = readSwitch(json["updateCatalog"]);
            if (isReplyTime(json["repliesSeen"].str()))
                settings.repliesSeen = json["repliesSeen"].str();
            break;
        }
        return settings;
    }

    bool saveSettings(FileSystem &fs, const std::string &path, const Settings &settings)
    {
        const std::string   fresh = path + ".new";
        const size_t        language = static_cast<size_t>(settings.language);

        if (settings.theme >= kThemes.size() || language >= kLanguageCount || (fs.type(fresh) != EntryType::None && !fs.remove(fresh))
            || !fs.writeText(fresh, "{\"theme\":" + jsonQuote(kThemes[settings.theme].id) + ",\"language\":" + jsonQuote(kLanguageIds[language])
                             + ",\"updateApp\":" + (settings.updatesApp ? "true" : "false")
                             + ",\"updateCatalog\":" + (settings.updatesCatalog ? "true" : "false")
                             + (settings.repliesSeen.empty() ? "" : ",\"repliesSeen\":" + jsonQuote(settings.repliesSeen)) + "}\n"))
            return false;
        return (fs.type(path) == EntryType::None || fs.remove(path)) && fs.rename(fresh, path);
    }
}
