// SPDX-License-Identifier: GPL-3.0-or-later
// Stands in for PSL1GHT's <sysmodule/sysmodule.h> when the app's code is built for the tests on a
// PC: every system module counts as loaded.
#pragma once

#include <ppu-types.h>

#define SYSMODULE_LOADED 0x00

typedef enum
{
    SYSMODULE_SAVEDATA = 0x33,
} sysModuleId;

inline s32 sysModuleLoad(sysModuleId)
{
    return 0;
}

inline s32 sysModuleUnload(sysModuleId)
{
    return 0;
}

inline s32 sysModuleIsLoaded(sysModuleId)
{
    return SYSMODULE_LOADED;
}
