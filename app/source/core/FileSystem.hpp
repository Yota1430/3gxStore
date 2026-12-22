#pragma once
#include "core/ByteSource.hpp"
#include "core/Progress.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace core
{
    enum class EntryType { None, File, Directory, Error };

    class FileSystem
    {
    public:
        virtual ~FileSystem() = default;

        virtual EntryType   type(const std::string &path) = 0;
        virtual bool        rename(const std::string &from, const std::string &to) = 0;
        virtual bool        remove(const std::string &path) = 0;
        virtual bool        makeDir(const std::string &path) = 0;
        virtual bool        removeDir(const std::string &path) = 0;
        virtual bool        list(const std::string &path, std::vector<std::string> &names) = 0;
        virtual bool        walk(const std::string &path, const std::function<bool(const std::string &name, bool isDirectory)> &visit) = 0;
        virtual bool        size(const std::string &path, uint32_t &out) = 0;
        virtual bool        readText(const std::string &path, std::string &out, size_t maxSize) = 0;
        virtual bool        writeText(const std::string &path, const std::string &text) = 0;
        virtual bool        hash(const std::string &path, std::string &sha256, uint32_t &size) = 0;
        virtual std::unique_ptr<ByteSource> open(const std::string &path) = 0;

        Progress            &progress() { return _progress; }

    private:
        Progress            _progress;
    };
}
