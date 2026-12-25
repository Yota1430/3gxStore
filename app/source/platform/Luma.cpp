#include "platform/Luma.hpp"

#include <3ds.h>
#include <atomic>
#include <cstring>
#include <memory>
#include <new>

namespace platform
{
    using core::ForkState;
    using core::LoaderState;

    static constexpr u32    kLumaInfo = 0x10000;
    static constexpr s32    kInfoVersion = 0, kInfoSdMode = 0x203, kInfoPath = 0x400;
    static constexpr s32    kPathBytes = 160;
    static constexpr u32    kForkMagic = 0x584D4C59, kFeatureRevision = 1u << 4, kFeatureOldPlugins = 1u << 8;
    static constexpr u32    kRevisionSize = 64;
    static constexpr int    kPortTries = 100, kConnectTries = 5;
    static constexpr s64    kPortWait = 10 * 1000 * 1000;

    namespace
    {
        struct Probe
        {
            ForkState           fork = ForkState::Unknown;
            LoaderState         loader = LoaderState::Unknown;
            char                revision[kRevisionSize + 1] = {};
            bool                canLoadOld = false;
            std::atomic<bool>   done { false };
        };
        using ProbePtr = std::shared_ptr<Probe>;
    }

    static ForkState askPort(Probe &probe)
    {
        Handle port = 0;
        Result opened = svcConnectToPort(&port, "plg:ldr");

        for (int i = 0; i < kConnectTries && R_FAILED(opened) && R_DESCRIPTION(opened) != RD_NOT_FOUND; i++)
        {
            svcSleepThread(kPortWait * 5);
            opened = svcConnectToPort(&port, "plg:ldr");
        }
        if (R_FAILED(opened))
        {
            if (R_DESCRIPTION(opened) != RD_NOT_FOUND)
                return ForkState::Unknown;
            probe.loader = LoaderState::Missing;
            return ForkState::Absent;
        }

        u32         *command = getThreadCommandBuffer();
        ForkState   fork = ForkState::Unknown;

        command[0] = IPC_MakeHeader(0x800, 1, 0);
        command[1] = kForkMagic;
        if (R_SUCCEEDED(svcSendSyncRequest(port)))
        {
            const bool  isFork = R_SUCCEEDED(static_cast<Result>(command[1])) && command[0] == IPC_MakeHeader(0x800, 4, 0) && command[2] == kForkMagic;
            const u32   features = isFork ? command[4] : 0;

            fork = isFork ? ForkState::Present : ForkState::Absent;
            probe.canLoadOld = (features & kFeatureOldPlugins) != 0;
            if ((features & kFeatureRevision) != 0)
            {
                command[0] = IPC_MakeHeader(0x804, 1, 2);
                command[1] = kForkMagic;
                command[2] = IPC_Desc_Buffer(kRevisionSize, IPC_BUFFER_RW);
                command[3] = reinterpret_cast<u32>(probe.revision);
                if (R_FAILED(svcSendSyncRequest(port)) || R_FAILED(static_cast<Result>(command[1])))
                    probe.revision[0] = '\0';
            }
        }
        command[0] = IPC_MakeHeader(2, 0, 0);
        if (R_SUCCEEDED(svcSendSyncRequest(port)) && command[0] == IPC_MakeHeader(2, 2, 0) && R_SUCCEEDED(static_cast<Result>(command[1])))
            probe.loader = command[2] != 0 ? LoaderState::On : LoaderState::Off;
        svcCloseHandle(port);
        return fork;
    }

    static void probeThread(void *argument)
    {
        const std::unique_ptr<ProbePtr> probe(static_cast<ProbePtr *>(argument));

        (*probe)->fork = askPort(**probe);
        (*probe)->done = true;
    }

    static void detectFork(core::RunningLuma &out)
    {
        const ProbePtr  probe = std::make_shared<Probe>();
        ProbePtr        *shared = new (std::nothrow) ProbePtr(probe);
        s32             priority = 0x30;

        out.fork = ForkState::Unknown;
        if (shared == nullptr)
            return;
        svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
        if (threadCreate(probeThread, shared, 8 * 1024, priority, -2, true) == nullptr)
        {
            delete shared;
            return;
        }
        for (int i = 0; i < kPortTries && !probe->done; i++)
            svcSleepThread(kPortWait);
        if (!probe->done)
            return;
        out.fork = probe->fork;
        out.loader = probe->loader;
        out.revision = probe->revision;
        out.canLoadOld = probe->canLoadOld;
    }

    static std::string launchedPath()
    {
        std::string path;

        for (s32 offset = 0; offset < kPathBytes; offset += 8)
        {
            s64 part = 0;
            u16 letters[4];

            if (R_FAILED(svcGetSystemInfo(&part, kLumaInfo, kInfoPath + offset)))
                return std::string();
            std::memcpy(letters, &part, sizeof(letters));
            for (u16 letter : letters)
            {
                if (letter == 0)
                    return path;
                path += letter < 0x80 ? static_cast<char>(letter) : '?';
            }
        }
        return path;
    }

    core::RunningLuma detectLuma()
    {
        core::RunningLuma   out;
        s64                 value = 0;

        if (R_SUCCEEDED(svcGetSystemInfo(&value, kLumaInfo, kInfoVersion)))
            out.system = static_cast<u32>(value);
        if (!out.isLuma())
        {
#ifdef STORE_TEST
            out.system = SYSTEM_VERSION(13, 0, 0);
            out.path = "sdmc:/boot.firm";
            out.isSdMode = true;
#endif
            return out;
        }
        value = 0;
        out.isSdMode = R_SUCCEEDED(svcGetSystemInfo(&value, kLumaInfo, kInfoSdMode)) && value != 0;
        out.path = launchedPath();
        detectFork(out);
        return out;
    }

    bool requestReboot()
    {
        if (R_SUCCEEDED(ptmSysmInit()))
        {
            const Result result = PTMSYSM_RebootAsync(0);

            ptmSysmExit();
            if (R_SUCCEEDED(result))
                return true;
        }
        return R_SUCCEEDED(APT_HardwareResetAsync());
    }
}
