// SPDX-License-Identifier: GPL-3.0-or-later
#include "console/Cobra.h"

#include "log/DebugLog.h"
#include "csu_paths.h"

#include <ppu-lv2.h>
#include <stdint.h>
#include <sys/file.h>

// psdevwiki's syscall table lists syscall 35 and sys_sm_shutdown's 0x8201, archived at
// https://web.archive.org/web/20260818233001/https://www.psdevwiki.com/ps3/LV2_Functions_and_Syscalls

namespace
{
// Cobra answers on syscall 8; asked for its version, it fails on a console without it
// (SC_COBRA_SYSCALL8 and SYSCALL8_OPCODE_GET_VERSION of
// https://github.com/aldostools/webMAN-MOD/blob/master/cobra/syscall8.h).
const u64 kCobraSyscall = 8;
const u64 kCobraVersion = 0x7000;
// Cobra's syscall 35 maps a path to another for the whole system, as webMAN MOD maps its files
// (sys_map_path of
// https://github.com/aldostools/webMAN-MOD/blob/master/_Projects_/rawseciso/storage.h).
const u64 kCobraMapPath = 35;
// sys_sm_shutdown, asked to load LPAR 1, which restarts the console, as webMAN MOD's installer
// does (https://github.com/aldostools/webMAN-MOD/blob/master/_Projects_/updater/source/main.c).
const u64 kSyscallSmShutdown = 379;
const u64 kRestart = 0x8201;
// The system writes this as it starts and removes it as it shuts down; found at the next start, it
// makes the system say it was not turned off properly. webMAN MOD's installer removes it before it
// restarts.
const char kRunningMark[] = "/dev_hdd0/tmp/turnoff";

/** Asks Cobra for its version; negative without Cobra. */
s32 CobraVersion(u32 *version)
{
    lv2syscall2(kCobraSyscall, kCobraVersion,
                static_cast<u64>(reinterpret_cast<uintptr_t>(version)));
    return_to_user_prog(s32);
}

/** Maps a path to another; negative without Cobra. */
s32 MapPath(const char *path, const char *target)
{
    lv2syscall2(kCobraMapPath, static_cast<u64>(reinterpret_cast<uintptr_t>(path)),
                static_cast<u64>(reinterpret_cast<uintptr_t>(target)));
    return_to_user_prog(s32);
}

/** Asks the system to shut down in the given way; it answers only when it refuses. */
s32 Shutdown(u64 action)
{
    lv2syscall3(kSyscallSmShutdown, action, 0, 0);
    return_to_user_prog(s32);
}
} // namespace

bool CobraRuns()
{
    u32 version = 0;
    return CobraVersion(&version) >= 0;
}

bool MapCurrentLists(const std::string &directory)
{
    const s32 mapped = MapPath(CSU_CURRENT_DIR, directory.c_str());
    if (mapped != 0)
    {
        debugPrintf("MapCurrentLists: %s not mapped: %x\n", directory.c_str(),
                    static_cast<unsigned int>(mapped));
    }
    return mapped == 0;
}

void RestartConsole()
{
    sysFsUnlink(kRunningMark);
    const s32 refused = Shutdown(kRestart);
    debugPrintf("RestartConsole: the system refused with %x\n", static_cast<unsigned int>(refused));
}
