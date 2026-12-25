#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace core
{
    constexpr size_t kMaxRepliesSize = 128 * 1024;

    struct Reply
    {
        std::string date, body;
    };

    struct RequestThread
    {
        std::string         name, date;
        std::vector<Reply>  replies;
    };

    struct RequestReplies
    {
        std::string                 latest;
        std::vector<RequestThread>  threads;
    };

    bool        isReplyTime(std::string_view text);
    bool        isLaterReply(std::string_view time, std::string_view than);
    std::string requestSender(std::string_view token);
    bool        parseReplies(std::string_view text, RequestReplies &out);
}
