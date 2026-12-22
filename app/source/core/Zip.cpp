#include "core/Zip.hpp"

#include <algorithm>
#include <cstring>
#include <new>
#include <zlib.h>

namespace core
{
    namespace
    {
        constexpr uint32_t  kEndSignature = 0x06054B50, kCentralSignature = 0x02014B50, kLocalSignature = 0x04034B50,
                            kZip64Locator = 0x07064B50;
        constexpr uint32_t  kEndSize = 22, kCentralSize = 46, kLocalSize = 30, kZip64LocatorSize = 20;
        constexpr size_t    kChunk = 32 * 1024;

        uint16_t get16(const uint8_t *p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
        uint32_t get32(const uint8_t *p) { return get16(p) | static_cast<uint32_t>(get16(p + 2)) << 16; }

        struct Entry
        {
            uint32_t    offset = 0;
            uint32_t    packed = 0;
            uint16_t    method = 0;
            bool        found = false;
        };

        struct Directory
        {
            uint32_t    offset = 0, size = 0;
            uint16_t    count = 0;
        };

        class Window
        {
        public:
            explicit Window(ByteSource &source): _source(source), _data(4096) {}

            const uint8_t *get(uint32_t offset, size_t count)
            {
                if (count > _data.size())
                    _data.resize(count);
                if (offset < _start || offset - _start > _filled || _filled - (offset - _start) < count)
                {
                    if (offset > _source.size() || _source.size() - offset < count)
                        return nullptr;
                    _start = offset;
                    _filled = std::min<size_t>(_data.size(), _source.size() - offset);
                    if (!_source.read(offset, _data.data(), _filled))
                    {
                        _filled = 0;
                        return nullptr;
                    }
                }
                return _data.data() + (offset - _start);
            }

        private:
            ByteSource              &_source;
            std::vector<uint8_t>    _data;
            uint32_t                _start = 0;
            size_t                  _filled = 0;
        };

        ZipError findDirectory(ByteSource &source, Directory &out)
        {
            if (source.size() < kEndSize)
                return ZipError::BadArchive;

            const uint32_t          tailSize = std::min<uint32_t>(source.size(), kEndSize + 0xFFFF);
            const uint32_t          tailStart = source.size() - tailSize;
            std::vector<uint8_t>    tail(tailSize);

            if (!source.read(tailStart, tail.data(), tailSize))
                return ZipError::BadArchive;
            for (uint32_t i = tailSize - kEndSize + 1; i-- > 0;)
            {
                const uint8_t *end = tail.data() + i;

                if (get32(end) != kEndSignature || get16(end + 20) != tailSize - i - kEndSize)
                    continue;

                const uint32_t position = tailStart + i;

                out.count = get16(end + 10);
                out.size = get32(end + 12);
                out.offset = get32(end + 16);
                if (get16(end + 4) != 0 || get16(end + 6) != 0 || get16(end + 8) != out.count)
                    return ZipError::Unsupported;
                if (out.count == 0xFFFF || out.size == 0xFFFFFFFF || out.offset == 0xFFFFFFFF
                    || (i >= kZip64LocatorSize && get32(end - kZip64LocatorSize) == kZip64Locator))
                    return ZipError::Unsupported;
                return out.offset <= position && out.size <= position - out.offset ? ZipError::None : ZipError::BadArchive;
            }
            return ZipError::BadArchive;
        }

        ZipError findEntries(Window &window, const Directory &directory, const std::vector<ZipRequest> &requests, std::vector<Entry> &entries)
        {
            uint32_t        position = directory.offset;
            const uint32_t  limit = directory.offset + directory.size;

            for (uint16_t n = 0; n < directory.count; n++)
            {
                const uint8_t *header = limit - position >= kCentralSize ? window.get(position, kCentralSize) : nullptr;

                if (header == nullptr || get32(header) != kCentralSignature)
                    return ZipError::BadArchive;

                const uint16_t  flags = get16(header + 8);
                const uint16_t  nameSize = get16(header + 28);
                const uint32_t  total = kCentralSize + nameSize + get16(header + 30) + get16(header + 32);
                const uint32_t  size = get32(header + 24);
                const uint16_t  disk = get16(header + 34);
                Entry           entry;

                entry.method = get16(header + 10);
                entry.packed = get32(header + 20);
                entry.offset = get32(header + 42);
                entry.found = true;
                if (limit - position < total)
                    return ZipError::BadArchive;

                const uint8_t *name = window.get(position + kCentralSize, nameSize);

                if (name == nullptr)
                    return ZipError::BadArchive;
                for (size_t i = 0; i < requests.size(); i++)
                {
                    if (requests[i].name.size() != nameSize || std::memcmp(requests[i].name.data(), name, nameSize) != 0)
                        continue;
                    if (entries[i].found)
                        return ZipError::Duplicate;
                    if ((flags & (1 << 0 | 1 << 5 | 1 << 6 | 1 << 13)) != 0 || disk != 0 || (entry.method != 0 && entry.method != 8)
                        || entry.packed == 0xFFFFFFFF || size == 0xFFFFFFFF || entry.offset == 0xFFFFFFFF)
                        return ZipError::Unsupported;
                    if (size != requests[i].size || (entry.method == 0 && entry.packed != size))
                        return ZipError::BadSize;
                    entries[i] = entry;
                }
                position += total;
            }
            for (const Entry &entry : entries)
                if (!entry.found)
                    return ZipError::Missing;
            return ZipError::None;
        }

        ZipError findData(Window &window, const Directory &directory, const ZipRequest &request, const Entry &entry, uint32_t &data)
        {
            if (entry.offset > directory.offset || directory.offset - entry.offset < kLocalSize)
                return ZipError::BadArchive;

            const uint8_t *header = window.get(entry.offset, kLocalSize);

            if (header == nullptr || get32(header) != kLocalSignature || get16(header + 8) != entry.method || get16(header + 26) != request.name.size())
                return ZipError::BadArchive;
            if ((get16(header + 6) & 1) != 0)
                return ZipError::Unsupported;

            const uint32_t skip = kLocalSize + get16(header + 26) + get16(header + 28);
            const uint32_t room = directory.offset - entry.offset;

            if (skip > room || entry.packed > room - skip)
                return ZipError::BadArchive;

            const uint8_t *name = window.get(entry.offset + kLocalSize, request.name.size());

            if (name == nullptr || std::memcmp(name, request.name.data(), request.name.size()) != 0)
                return ZipError::BadArchive;
            data = entry.offset + skip;
            return ZipError::None;
        }

        struct Buffers
        {
            uint8_t in[kChunk], out[kChunk];
        };

        ZipError copyStored(ByteSource &source, uint32_t position, uint32_t left, ByteSink &sink, Buffers &buffers, const std::function<bool()> &cancelled,
                            Progress *progress)
        {
            while (left > 0)
            {
                const size_t count = std::min<size_t>(left, kChunk);

                if (cancelled && cancelled())
                    return ZipError::Cancelled;
                if (!source.read(position, buffers.in, count))
                    return ZipError::BadArchive;
                if (!sink.write(buffers.in, count))
                    return ZipError::WriteFailed;
                if (progress != nullptr)
                    progress->addBytes(static_cast<uint32_t>(count));
                position += static_cast<uint32_t>(count);
                left -= static_cast<uint32_t>(count);
            }
            return ZipError::None;
        }

        ZipError inflateData(ByteSource &source, uint32_t position, uint32_t packed, uint32_t size, ByteSink &sink, Buffers &buffers,
                             const std::function<bool()> &cancelled, Progress *progress)
        {
            z_stream    stream = {};
            uint32_t    written = 0;
            ZipError    error = ZipError::None;
            int         status = Z_OK;

            if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
                return ZipError::WriteFailed;
            while (error == ZipError::None && status != Z_STREAM_END)
            {
                if (cancelled && cancelled())
                {
                    error = ZipError::Cancelled;
                    break;
                }
                if (stream.avail_in == 0 && packed > 0)
                {
                    const size_t count = std::min<size_t>(packed, kChunk);

                    if (!source.read(position, buffers.in, count))
                    {
                        error = ZipError::BadArchive;
                        break;
                    }
                    stream.next_in = buffers.in;
                    stream.avail_in = static_cast<uInt>(count);
                    position += static_cast<uint32_t>(count);
                    packed -= static_cast<uint32_t>(count);
                }
                stream.next_out = buffers.out;
                stream.avail_out = kChunk;
                status = inflate(&stream, Z_NO_FLUSH);

                const uint32_t count = static_cast<uint32_t>(kChunk - stream.avail_out);

                if (status != Z_OK && status != Z_STREAM_END)
                    error = ZipError::BadArchive;
                else if (count > size - written)
                    error = ZipError::BadSize;
                else if (count > 0 && !sink.write(buffers.out, count))
                    error = ZipError::WriteFailed;
                else
                {
                    written += count;
                    if (progress != nullptr)
                        progress->addBytes(count);
                }
            }
            if (error == ZipError::None && (stream.avail_in != 0 || packed != 0))
                error = ZipError::BadArchive;
            if (error == ZipError::None && written != size)
                error = ZipError::BadSize;
            inflateEnd(&stream);
            return error;
        }
    }

    ZipError extractZip(ByteSource &source, const std::vector<ZipRequest> &requests, const SinkFactory &openSink, const std::function<bool()> &cancelled,
                        Progress *progress)
    {
        Directory                   directory;
        std::vector<Entry>          entries(requests.size());
        std::unique_ptr<Buffers>    buffers(new (std::nothrow) Buffers);
        Window                      window(source);
        ZipError                    error = findDirectory(source, directory);

        if (!buffers)
            return ZipError::WriteFailed;
        if (error == ZipError::None)
            error = findEntries(window, directory, requests, entries);
        for (size_t i = 0; i < requests.size() && error == ZipError::None; i++)
        {
            uint32_t data = 0;

            error = findData(window, directory, requests[i], entries[i], data);
            if (error != ZipError::None)
                break;

            const std::unique_ptr<ByteSink> sink = openSink(i);

            if (!sink)
                return ZipError::WriteFailed;
            error = entries[i].method == 0
                ? copyStored(source, data, entries[i].packed, *sink, *buffers, cancelled, progress)
                : inflateData(source, data, entries[i].packed, requests[i].size, *sink, *buffers, cancelled, progress);
            if (!sink->close() && error == ZipError::None)
                error = ZipError::WriteFailed;
        }
        return error;
    }
}
