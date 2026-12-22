#pragma once
#include "core/ByteSource.hpp"
#include "core/Progress.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace core
{
    struct ZipRequest
    {
        std::string name;
        uint32_t    size = 0;
    };

    enum class ZipError
    {
        None,
        BadArchive,
        Unsupported,
        Missing,
        Duplicate,
        BadSize,
        WriteFailed,
        Cancelled,
    };

    using SinkFactory = std::function<std::unique_ptr<ByteSink>(size_t index)>;

    ZipError extractZip(ByteSource &source, const std::vector<ZipRequest> &requests, const SinkFactory &openSink,
                        const std::function<bool()> &cancelled = nullptr, Progress *progress = nullptr);
}
