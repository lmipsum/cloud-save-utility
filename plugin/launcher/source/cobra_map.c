// SPDX-License-Identifier: GPL-3.0-or-later
#include "cobra_map.h"

#include <stdint.h>
#include <sys/lv2_syscall.h>

#define SYSCALL_MAP_PATH 35

int cobra_map_path(const char *path, const char *target)
{
    lv2syscall2(SYSCALL_MAP_PATH, (uint64_t)(uintptr_t)path, (uint64_t)(uintptr_t)target);
    return_to_user_prog(int);
}
