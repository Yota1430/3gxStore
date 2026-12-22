#pragma once
#include <string>
#include <string_view>

namespace core
{
    constexpr size_t kMaxNotesSize = 256 * 1024;

    std::string releaseApiUrl(std::string_view downloadUrl, std::string_view apiBase);
    bool        readReleaseBody(std::string_view json, std::string &out);
    std::string plainMarkdown(std::string_view text);
}
