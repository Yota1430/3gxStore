#pragma once
#include "core/Progress.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>

namespace platform
{
#ifdef STORE_TEST
    constexpr bool kAllowLocalHttp = true;
#else
    constexpr bool kAllowLocalHttp = false;
#endif

    struct Transfer
    {
        explicit Transfer(core::Progress &shown): progress(shown) {}

        core::Progress      &progress;
        std::atomic<bool>   cancel { false };
    };

    enum class NetStatus
    {
        Ok,
        Cancelled,
        Mismatch,
        Failed,
    };

    struct NetResult
    {
        NetStatus   status = NetStatus::Failed;
        std::string message;
        long        http = 0;
    };

    bool    networkInit();
    void    networkExit();

    class HttpClient
    {
    public:
        HttpClient();
        ~HttpClient();
        HttpClient(const HttpClient &) = delete;
        HttpClient &operator=(const HttpClient &) = delete;

        NetResult   getFile(const std::string &url, const std::string &path, uint32_t size, Transfer &transfer);
        NetResult   getUnsized(const std::string &url, const std::string &path, uint32_t limit, Transfer &transfer, const char *accept = nullptr);

    private:
        struct Impl;

        NetResult   download(const std::string &url, const std::string &path, uint32_t limit, bool exact, Transfer &transfer, const char *accept);

        std::unique_ptr<Impl> _impl;
    };
}
