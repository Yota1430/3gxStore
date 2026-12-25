#include "platform/Network.hpp"
#include "core/SafePath.hpp"
#include "core/Strings.hpp"
#include "../../certs/RootCerts.h"

#include <3ds.h>
#include <cstdio>
#include <cstdlib>
#include <curl/curl.h>
#include <malloc.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

namespace platform
{
    using core::Str;

    static constexpr size_t kSocketBufferSize = 0x100000;

    static u32          *g_socketBuffer = nullptr;
    static bool         g_socketReady = false;
    static bool         g_randomReady = false;
    static bool         g_curlReady = false;
    static Result       g_initResult = 0;

    bool networkInit()
    {
        u8      probe[16];
        Result  result = sslcInit(0);

        if (R_SUCCEEDED(result))
        {
            g_randomReady = true;
            result = sslcGenerateRandomData(probe, sizeof(probe));
        }
        if (R_SUCCEEDED(result))
        {
            g_socketBuffer = static_cast<u32 *>(memalign(0x1000, kSocketBufferSize));
            result = g_socketBuffer != nullptr ? socInit(g_socketBuffer, kSocketBufferSize) : -1;
            g_socketReady = R_SUCCEEDED(result);
        }
        if (g_socketReady && curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK)
        {
            g_curlReady = true;
            return true;
        }
        g_initResult = result;
        return false;
    }

    static std::string initErrorText()
    {
        char code[16];

        if (g_initResult == 0)
            return core::tr(Str::NetNotReady);
        std::snprintf(code, sizeof(code), "%08lX", static_cast<unsigned long>(g_initResult));
        return core::fill(Str::NetSetupCode, code);
    }

    void networkExit()
    {
        if (g_curlReady)
            curl_global_cleanup();
        if (g_socketReady)
            socExit();
        if (g_randomReady)
            sslcExit();
        std::free(g_socketBuffer);
        g_socketBuffer = nullptr;
        g_curlReady = g_socketReady = g_randomReady = false;
    }

    static int verifyCertificate(void *, mbedtls_x509_crt *, int, uint32_t *flags)
    {
        *flags &= ~static_cast<uint32_t>(MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE);
        return 0;
    }

    static CURLcode setUpTls(CURL *, void *sslConfig, void *userdata)
    {
        mbedtls_ssl_config *config = static_cast<mbedtls_ssl_config *>(sslConfig);

        mbedtls_ssl_conf_ca_chain(config, static_cast<mbedtls_x509_crt *>(userdata), nullptr);
        mbedtls_ssl_conf_verify(config, verifyCertificate, nullptr);
        return CURLE_OK;
    }

    namespace
    {
        struct Sink
        {
            FILE        *file = nullptr;
            size_t      limit = 0;
            size_t      total = 0;
            bool        tooLarge = false;
            bool        writeFailed = false;
            bool        needsLength = false;
            CURL        *curl = nullptr;
            Transfer    *transfer = nullptr;
        };
    }

    static size_t onData(char *data, size_t size, size_t count, void *userdata)
    {
        Sink            &sink = *static_cast<Sink *>(userdata);
        const size_t    bytes = size * count;

        if (sink.transfer->cancel)
            return 0;
        if (bytes > sink.limit - sink.total)
        {
            sink.tooLarge = true;
            return 0;
        }
        if (sink.needsLength)
        {
            curl_off_t length = 0;

            sink.needsLength = false;
            if (curl_easy_getinfo(sink.curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &length) == CURLE_OK && length > 0
                && length <= static_cast<curl_off_t>(sink.limit))
                sink.transfer->progress.setTotal(static_cast<uint32_t>(length));
        }
        if (std::fwrite(data, 1, bytes, sink.file) != bytes)
        {
            sink.writeFailed = true;
            return 0;
        }
        sink.total += bytes;
        sink.transfer->progress.addBytes(static_cast<uint32_t>(bytes));
        return bytes;
    }

    static int onProgress(void *userdata, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
    {
        return static_cast<Transfer *>(userdata)->cancel ? 1 : 0;
    }

    static std::string errorText(CURLcode code, long httpStatus)
    {
        std::string text;

        switch (code)
        {
            case CURLE_COULDNT_RESOLVE_HOST:
            case CURLE_COULDNT_CONNECT:
                text = core::tr(Str::NetConnect);
                break;
            case CURLE_OPERATION_TIMEDOUT:
                text = core::tr(Str::NetTimeout);
                break;
            case CURLE_PEER_FAILED_VERIFICATION:
                text = core::tr(Str::NetUntrusted);
                break;
            case CURLE_HTTP_RETURNED_ERROR:
                return core::fill(Str::NetServer, std::to_string(httpStatus));
            case CURLE_UNSUPPORTED_PROTOCOL:
            case CURLE_TOO_MANY_REDIRECTS:
                text = core::tr(Str::NetRedirect);
                break;
            case CURLE_OUT_OF_MEMORY:
                text = core::tr(Str::NoMemory);
                break;
            default:
                text = core::tr(Str::NetLost);
                break;
        }
        return text + core::fill(Str::NetCode, std::to_string(static_cast<int>(code)));
    }

    struct HttpClient::Impl
    {
        CURL                *curl = nullptr;
        mbedtls_x509_crt    roots;
        bool                ready = false;

        NetResult perform(const std::string &url, Sink &sink);
    };

    HttpClient::HttpClient(): _impl(new Impl)
    {
        Impl &impl = *_impl;

        mbedtls_x509_crt_init(&impl.roots);
        if (!g_curlReady)
            return;

        bool loaded = false;

        for (const RootCert &cert : kRootCerts)
            loaded = mbedtls_x509_crt_parse_der_nocopy(&impl.roots, cert.data, cert.size) == 0 || loaded;

        impl.curl = curl_easy_init();
        if (!loaded || impl.curl == nullptr)
            return;

        CURL        *curl = impl.curl;
        CURLcode    code = CURLE_OK;
        const auto  set = [&](CURLcode result)
        {
            if (code == CURLE_OK)
                code = result;
        };

        set(curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L));
        set(curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L));
        set(curl_easy_setopt(curl, CURLOPT_SSLVERSION, static_cast<long>(CURL_SSLVERSION_TLSv1_2)));
        set(curl_easy_setopt(curl, CURLOPT_CAINFO, static_cast<char *>(nullptr)));
        set(curl_easy_setopt(curl, CURLOPT_CAPATH, static_cast<char *>(nullptr)));
        set(curl_easy_setopt(curl, CURLOPT_SSL_CTX_FUNCTION, setUpTls));
        set(curl_easy_setopt(curl, CURLOPT_SSL_CTX_DATA, &impl.roots));
        set(curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https"));
        set(curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L));
        set(curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L));
        set(curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L));
        set(curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L));
        set(curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L));
        set(curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L));
        set(curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L));
        set(curl_easy_setopt(curl, CURLOPT_BUFFERSIZE, 32768L));
        set(curl_easy_setopt(curl, CURLOPT_USERAGENT, "3gxStore/" STORE_VERSION));
        set(curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, onData));
        set(curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, onProgress));
        set(curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L));
        impl.ready = code == CURLE_OK;
    }

    HttpClient::~HttpClient()
    {
        if (_impl->curl != nullptr)
            curl_easy_cleanup(_impl->curl);
        mbedtls_x509_crt_free(&_impl->roots);
    }

    NetResult HttpClient::Impl::perform(const std::string &url, Sink &sink)
    {
        if (!g_curlReady)
            return { NetStatus::Failed, initErrorText() };
        if (!ready)
            return { NetStatus::Failed, core::tr(Str::NetSetupFailed) };
        if (!core::isAllowedUrl(url, kAllowLocalHttp))
            return { NetStatus::Failed, core::tr(Str::NetBadUrl) };

        const bool  secure = url.compare(0, 8, "https://") == 0;
        long        status = 0;

        if (curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, secure ? "https" : "http") != CURLE_OK
            || curl_easy_setopt(curl, CURLOPT_URL, url.c_str()) != CURLE_OK
            || curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink) != CURLE_OK
            || curl_easy_setopt(curl, CURLOPT_XFERINFODATA, sink.transfer) != CURLE_OK)
            return { NetStatus::Failed, core::tr(Str::NetSetupFailed) };

        const CURLcode code = curl_easy_perform(curl);

        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        if (sink.transfer->cancel)
            return { NetStatus::Cancelled, "" };
        if (sink.tooLarge)
            return { NetStatus::Mismatch, "" };
        if (sink.writeFailed)
            return { NetStatus::Failed, core::tr(Str::SdWrite) };
        if (code != CURLE_OK)
            return { NetStatus::Failed, errorText(code, status), status };
        if (status != 200)
            return { NetStatus::Failed, errorText(CURLE_HTTP_RETURNED_ERROR, status), status };
        return { NetStatus::Ok, "" };
    }

    NetResult HttpClient::getFile(const std::string &url, const std::string &path, uint32_t size, Transfer &transfer)
    {
        return download(url, path, size, true, transfer, nullptr);
    }

    NetResult HttpClient::getUnsized(const std::string &url, const std::string &path, uint32_t limit, Transfer &transfer, const char *header)
    {
        const NetResult result = download(url, path, limit, false, transfer, header);

        return result.status == NetStatus::Mismatch ? NetResult { NetStatus::Failed, core::tr(Str::NetTooLarge) } : result;
    }

    NetResult HttpClient::download(const std::string &url, const std::string &path, uint32_t limit, bool exact, Transfer &transfer, const char *header)
    {
        Sink sink;

        sink.file = std::fopen(path.c_str(), "wb");
        if (sink.file == nullptr)
            return { NetStatus::Failed, core::tr(Str::SdWrite) };
        std::setvbuf(sink.file, nullptr, _IOFBF, 64 * 1024);
        sink.limit = limit;
        sink.needsLength = !exact;
        sink.curl = _impl->curl;
        sink.transfer = &transfer;

        curl_slist *headers = header != nullptr ? curl_slist_append(nullptr, header) : nullptr;

        if (_impl->ready)
            curl_easy_setopt(_impl->curl, CURLOPT_HTTPHEADER, headers);

        NetResult   result = _impl->perform(url, sink);
        const bool  flushed = std::fflush(sink.file) == 0;
        const bool  closed = std::fclose(sink.file) == 0;

        if (_impl->ready)
            curl_easy_setopt(_impl->curl, CURLOPT_HTTPHEADER, static_cast<curl_slist *>(nullptr));
        curl_slist_free_all(headers);

        if (result.status != NetStatus::Ok)
            return result;
        if (!flushed || !closed)
            return { NetStatus::Failed, core::tr(Str::SdWrite) };
        if (exact && sink.total != limit)
            return { NetStatus::Mismatch, "" };
        return result;
    }
}
