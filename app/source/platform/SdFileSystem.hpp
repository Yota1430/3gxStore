#pragma once
#include "core/FileSystem.hpp"
#include "core/Zip.hpp"

#include <memory>

namespace platform
{
    class SdFileSystem : public core::FileSystem
    {
    public:
        core::EntryType type(const std::string &path) override;
        bool            rename(const std::string &from, const std::string &to) override;
        bool            remove(const std::string &path) override;
        bool            makeDir(const std::string &path) override;
        bool            removeDir(const std::string &path) override;
        bool            list(const std::string &path, std::vector<std::string> &names) override;
        bool            walk(const std::string &path, const std::function<bool(const std::string &name, bool isDirectory)> &visit) override;
        bool            size(const std::string &path, uint32_t &out) override;
        bool            readText(const std::string &path, std::string &out, size_t maxSize) override;
        bool            writeText(const std::string &path, const std::string &text) override;
        bool            hash(const std::string &path, std::string &sha256, uint32_t &size) override;
        std::unique_ptr<core::ByteSource> open(const std::string &path) override;
    };

    std::unique_ptr<core::ByteSource>   openSource(const std::string &path);
    std::unique_ptr<core::ByteSink>     openSink(const std::string &path);

    bool    sdFreeSpace(uint64_t &out);
}
