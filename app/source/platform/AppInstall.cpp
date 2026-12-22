#include "platform/AppInstall.hpp"

#include <algorithm>
#include <memory>
#include <new>

namespace platform
{
    bool isHomebrew() { return envIsHomebrew(); }

    void reopenAtExit() { aptSetChainloaderToSelf(); }

    static Result copyFile(Handle from, Handle to, uint32_t size, core::Progress &progress)
    {
        constexpr u32                   kBufferSize = 128 * 1024;
        const std::unique_ptr<u8[]>     buffer(new (std::nothrow) u8[kBufferSize]);

        if (!buffer)
            return MAKERESULT(RL_PERMANENT, RS_OUTOFRESOURCE, RM_APPLICATION, RD_OUT_OF_MEMORY);
        for (u32 offset = 0; offset < size;)
        {
            const u32   wanted = std::min(kBufferSize, size - offset);
            u32         read = 0, written = 0;
            Result      result = FSFILE_Read(from, &read, offset, buffer.get(), wanted);

            if (R_SUCCEEDED(result) && read == wanted)
                result = FSFILE_Write(to, &written, offset, buffer.get(), read, 0);
            if (R_FAILED(result))
                return result;
            if (read != wanted || written != wanted)
                return MAKERESULT(RL_PERMANENT, RS_INVALIDSTATE, RM_APPLICATION, RD_INVALID_SIZE);
            offset += written;
            progress.addBytes(written);
        }
        return 0;
    }

    static TitleResult installFile(Handle file, uint32_t size, core::Progress &progress)
    {
        AM_TitleEntry   info = {};
        u64             self = 0, length = 0;
        Handle          target = 0;
        Result          result = FSFILE_GetSize(file, &length);

        if (R_FAILED(result))
            return { TitleStatus::Failed, result };
        if (length != size || R_FAILED(AM_GetCiaFileInfo(MEDIATYPE_SD, &info, file)))
            return { TitleStatus::BadFile, 0 };
        result = APT_GetProgramID(&self);
        if (R_FAILED(result))
            return { TitleStatus::Failed, result };
        if (info.titleID != self)
            return { TitleStatus::OtherApp, 0 };

        result = AM_StartCiaInstall(MEDIATYPE_SD, &target);
        if (R_FAILED(result))
            return { TitleStatus::Failed, result };
        result = copyFile(file, target, size, progress);
        if (R_FAILED(result))
        {
            AM_CancelCIAInstall(target);
            return { TitleStatus::Failed, result };
        }
        result = AM_FinishCiaInstall(target);
        return { R_SUCCEEDED(result) ? TitleStatus::Ok : TitleStatus::Failed, result };
    }

    TitleResult installSelf(const std::string &path, uint32_t size, core::Progress &progress)
    {
        constexpr char  kDevice[] = "sdmc:";
        Handle          file = 0;
        TitleResult     out;

        if (path.compare(0, sizeof(kDevice) - 1, kDevice) != 0)
            return out;
        out.code = amInit();
        if (R_FAILED(out.code))
            return out;
        progress.begin(core::Str::Installing, core::Unit::Bytes, size);
        out.code = FSUSER_OpenFileDirectly(&file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, path.c_str() + sizeof(kDevice) - 1), FS_OPEN_READ, 0);
        if (R_SUCCEEDED(out.code))
        {
            out = installFile(file, size, progress);
            FSFILE_Close(file);
        }
        amExit();
        return out;
    }
}
