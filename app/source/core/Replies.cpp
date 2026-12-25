#include "core/Replies.hpp"
#include "core/Json.hpp"
#include "core/Sha256.hpp"
#include "core/Text.hpp"

#include <algorithm>

namespace core
{
    static constexpr size_t kMaxName = 120, kMaxDate = 10, kMaxBody = 2000;

    bool isReplyTime(std::string_view text)
    {
        return !text.empty() && text.size() <= 15 && (text.size() == 1 || text[0] != '0')
            && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
    }

    bool isLaterReply(std::string_view time, std::string_view than)
    {
        if (!isReplyTime(time) || !isReplyTime(than))
            return isReplyTime(time);
        return time.size() != than.size() ? time.size() > than.size() : time > than;
    }

    std::string requestSender(std::string_view token)
    {
        const std::string   source = "3gx-store:" + std::string(token);
        Sha256              hash;

        if (token.empty())
            return std::string();
        hash.update(reinterpret_cast<const uint8_t *>(source.data()), source.size());
        return hexText(hash.finish()).substr(0, 32);
    }

    bool parseReplies(std::string_view text, RequestReplies &out)
    {
        std::string error;
        Json        json;

        out = RequestReplies();
        if (!Json::parse(text, json, error) || !json["items"].isArray() || !isReplyTime(json["latest"].str()))
            return false;
        out.latest = json["latest"].str();
        for (const Json &item : json["items"].items())
        {
            RequestThread thread;

            thread.name = cleanText(item["name"].str(), kMaxName);
            thread.date = cleanText(item["date"].str(), kMaxDate);
            for (const Json &reply : item["replies"].items())
                thread.replies.push_back({ cleanText(reply["date"].str(), kMaxDate), cleanText(reply["body"].str(), kMaxBody, true) });
            out.threads.push_back(std::move(thread));
        }
        return true;
    }
}
