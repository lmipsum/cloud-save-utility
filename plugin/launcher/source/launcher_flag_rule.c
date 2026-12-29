// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher_flag_rule.h"

/** "CSUL" in ASCII, the key's high half. */
#define FLAG_KEY_MARK 0x4353554cull

uint64_t launcher_flag_key(uint32_t process)
{
    return (FLAG_KEY_MARK << 32) | process;
}

enum launcher_start launcher_start_rule(int flag_made, int thread_made, uint64_t thread)
{
    if (!flag_made)
    {
        return LAUNCHER_START_NOTHING;
    }
    if (!thread_made)
    {
        return LAUNCHER_START_DROP_FLAG;
    }
    return (thread & ~LAUNCHER_FLAG_THREAD_BITS) != 0 ? LAUNCHER_START_STOP_THREAD
                                                      : LAUNCHER_START_RUNNING;
}

enum launcher_wait launcher_wait_rule(uint64_t pattern, int xmb_up, int disk_ready)
{
    if (launcher_stop_asked(pattern))
    {
        return LAUNCHER_WAIT_STOPPED;
    }
    return xmb_up && disk_ready ? LAUNCHER_WAIT_READY : LAUNCHER_WAIT_ON;
}

enum launcher_stop launcher_stop_rule(enum launcher_find find, uint64_t pattern)
{
    switch (find)
    {
    case LAUNCHER_FIND_MISSING:
        return LAUNCHER_STOP_NOTHING;
    case LAUNCHER_FIND_FOUND:
        return (pattern & LAUNCHER_FLAG_ENDED) ? LAUNCHER_STOP_JOIN : LAUNCHER_STOP_WAIT;
    default:
        return LAUNCHER_STOP_WAIT;
    }
}

int launcher_stop_asked(uint64_t pattern)
{
    return (pattern & LAUNCHER_FLAG_STOP) != 0;
}
