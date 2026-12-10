// SPDX-License-Identifier: GPL-3.0-or-later
// Stands in for PSL1GHT's <sys/memory.h> when the app's code is built for the tests on a PC: a
// memory container is only a number there, as the tests' save API needs no memory of its own.
#pragma once

#include <cstddef>

#include <ppu-types.h>

typedef u32 sys_mem_container_t;

inline s32 sysMemContainerCreate(sys_mem_container_t *container, std::size_t)
{
    *container = 1;
    return 0;
}

inline s32 sysMemContainerDestroy(sys_mem_container_t)
{
    return 0;
}
