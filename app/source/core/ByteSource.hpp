#pragma once
#include <cstddef>
#include <cstdint>

namespace core
{
    class ByteSource
    {
    public:
        virtual ~ByteSource() = default;

        virtual uint32_t    size() const = 0;
        virtual bool        read(uint32_t offset, void *out, size_t count) = 0;
    };

    class ByteSink
    {
    public:
        virtual ~ByteSink() = default;

        virtual bool        write(const void *data, size_t count) = 0;
        virtual bool        close() = 0;
    };
}
