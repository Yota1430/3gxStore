#include "platform/SdFileSystem.hpp"

#include <3ds.h>
#include <cerrno>
#include <cstdio>
#include <dirent.h>
#include <mbedtls/sha256.h>
#include <memory>
#include <new>
#include <sys/stat.h>
#include <unistd.h>

namespace platform
{
    using core::EntryType;

    namespace
    {
        struct FileCloser
        {
            void operator()(FILE *file) const { std::fclose(file); }
        };
        using FilePtr = std::unique_ptr<FILE, FileCloser>;

        class SdSource : public core::ByteSource
        {
        public:
            SdSource(FilePtr file, uint32_t size): _file(std::move(file)), _size(size) {}

            uint32_t size() const override { return _size; }

            bool read(uint32_t offset, void *out, size_t count) override
            {
                return offset <= _size && count <= _size - offset && std::fseek(_file.get(), static_cast<long>(offset), SEEK_SET) == 0
                    && std::fread(out, 1, count, _file.get()) == count;
            }

        private:
            FilePtr     _file;
            uint32_t    _size;
        };

        class SdSink : public core::ByteSink
        {
        public:
            explicit SdSink(FilePtr file): _file(std::move(file)) {}

            bool write(const void *data, size_t count) override { return std::fwrite(data, 1, count, _file.get()) == count; }

            bool close() override
            {
                const bool flushed = std::fflush(_file.get()) == 0;

                return std::fclose(_file.release()) == 0 && flushed;
            }

        private:
            FilePtr _file;
        };
    }

    static std::string systemPath(const std::string &path) { return !path.empty() && path.back() == ':' ? path + "/" : path; }

    EntryType SdFileSystem::type(const std::string &path)
    {
        struct stat info;

        if (stat(systemPath(path).c_str(), &info) != 0)
            return errno == ENOENT || errno == ENOTDIR ? EntryType::None : EntryType::Error;
        return S_ISDIR(info.st_mode) ? EntryType::Directory : EntryType::File;
    }

    bool SdFileSystem::rename(const std::string &from, const std::string &to)
    {
        return type(to) == EntryType::None && std::rename(from.c_str(), to.c_str()) == 0;
    }

    bool SdFileSystem::remove(const std::string &path) { return unlink(path.c_str()) == 0; }
    bool SdFileSystem::makeDir(const std::string &path) { return mkdir(path.c_str(), 0777) == 0; }

    bool SdFileSystem::removeDir(const std::string &path)
    {
        std::vector<std::string> names;

        return list(path, names) && names.empty() && rmdir(path.c_str()) == 0;
    }

    bool SdFileSystem::list(const std::string &path, std::vector<std::string> &names)
    {
        names.clear();
        return walk(path, [&](const std::string &name, bool)
        {
            names.push_back(name);
            return true;
        });
    }

    bool SdFileSystem::walk(const std::string &path, const std::function<bool(const std::string &name, bool isDirectory)> &visit)
    {
        DIR *dir = opendir(systemPath(path).c_str());

        if (dir == nullptr)
            return false;

        bool ok = true;

        for (;;)
        {
            errno = 0;

            const dirent *entry = readdir(dir);

            if (entry == nullptr)
            {
                ok = errno == 0;
                break;
            }

            const std::string name = entry->d_name;

            if (name == "." || name == "..")
                continue;

            const bool isDirectory = entry->d_type == DT_DIR || (entry->d_type != DT_REG && type(path + "/" + name) == EntryType::Directory);

            if (!visit(name, isDirectory))
                break;
        }
        closedir(dir);
        return ok;
    }

    bool SdFileSystem::size(const std::string &path, uint32_t &out)
    {
        struct stat info;

        if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0 || static_cast<uint64_t>(info.st_size) > UINT32_MAX)
            return false;
        out = static_cast<uint32_t>(info.st_size);
        return true;
    }

    bool SdFileSystem::readText(const std::string &path, std::string &out, size_t maxSize)
    {
        struct stat info;

        out.clear();
        if (stat(path.c_str(), &info) != 0 || info.st_size < 0 || static_cast<uint64_t>(info.st_size) > maxSize)
            return false;

        FilePtr file(std::fopen(path.c_str(), "rb"));

        if (!file)
            return false;
        out.resize(static_cast<size_t>(info.st_size));
        return std::fread(&out[0], 1, out.size(), file.get()) == out.size();
    }

    bool SdFileSystem::writeText(const std::string &path, const std::string &text)
    {
        FILE *file = std::fopen(path.c_str(), "wb");

        if (file == nullptr)
            return false;

        const bool written = std::fwrite(text.data(), 1, text.size(), file) == text.size() && std::fflush(file) == 0;

        return std::fclose(file) == 0 && written;
    }

    bool SdFileSystem::hash(const std::string &path, std::string &sha256, uint32_t &size)
    {
        constexpr size_t            kBufferSize = 64 * 1024;
        FilePtr                     file(std::fopen(path.c_str(), "rb"));
        std::unique_ptr<uint8_t[]>  buffer(new (std::nothrow) uint8_t[kBufferSize]);

        if (!file || !buffer)
            return false;
        std::setvbuf(file.get(), nullptr, _IONBF, 0);

        mbedtls_sha256_context  context;
        uint8_t                 digest[32];
        uint64_t                total = 0;
        size_t                  got;
        bool                    ok;

        mbedtls_sha256_init(&context);
        ok = mbedtls_sha256_starts_ret(&context, 0) == 0;
        while (ok && (got = std::fread(buffer.get(), 1, kBufferSize, file.get())) > 0)
        {
            ok = mbedtls_sha256_update_ret(&context, buffer.get(), got) == 0;
            total += got;
            progress().addBytes(static_cast<uint32_t>(got));
        }
        ok = ok && std::ferror(file.get()) == 0 && total <= UINT32_MAX && mbedtls_sha256_finish_ret(&context, digest) == 0;
        mbedtls_sha256_free(&context);
        if (!ok)
            return false;

        size = static_cast<uint32_t>(total);
        sha256.clear();
        for (uint8_t byte : digest)
        {
            sha256 += "0123456789abcdef"[byte >> 4];
            sha256 += "0123456789abcdef"[byte & 15];
        }
        return true;
    }

    std::unique_ptr<core::ByteSource> SdFileSystem::open(const std::string &path) { return openSource(path); }

    std::unique_ptr<core::ByteSource> openSource(const std::string &path)
    {
        struct stat info;
        FilePtr     file(std::fopen(path.c_str(), "rb"));

        if (!file || stat(path.c_str(), &info) != 0 || info.st_size < 0 || static_cast<uint64_t>(info.st_size) > INT32_MAX)
            return nullptr;
        std::setvbuf(file.get(), nullptr, _IONBF, 0);
        return std::make_unique<SdSource>(std::move(file), static_cast<uint32_t>(info.st_size));
    }

    std::unique_ptr<core::ByteSink> openSink(const std::string &path)
    {
        FilePtr file(std::fopen(path.c_str(), "wb"));

        if (!file)
            return nullptr;
        std::setvbuf(file.get(), nullptr, _IONBF, 0);
        return std::make_unique<SdSink>(std::move(file));
    }

    bool sdFreeSpace(uint64_t &out)
    {
        FS_ArchiveResource resource = {};

        if (R_FAILED(FSUSER_GetSdmcArchiveResource(&resource)))
            return false;
        out = static_cast<uint64_t>(resource.freeClusters) * resource.clusterSize;
        return true;
    }
}
