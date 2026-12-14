// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher_flag.h"

#include <sys/process.h>
#include <sys/synchronization.h>

/**
 * @name lv2's sharing values for an event flag with an IPC key, which the SDK's header leaves out
 * @{
 */
/** The flag is shared by its IPC key. */
#define FLAG_PROCESS_SHARED 0x100
/** Make a new flag; fails when one has the key. */
#define FLAG_NEWLY_CREATED 0x1
/** Find the flag that has the key; make none. */
#define FLAG_NOT_CREATE 0x2
/** @} */
/** lv2's answer (ESRCH) when no flag has the key. */
#define NO_SUCH_FLAG ((int)0x80010005)

/**
 * The attributes of the flag.
 * @param flags FLAG_NEWLY_CREATED to make it, FLAG_NOT_CREATE to find it
 */
static sys_event_flag_attribute_t attributes(int flags)
{
    sys_event_flag_attribute_t attribute;
    sys_event_flag_attribute_initialize(attribute);
    attribute.attr_pshared = FLAG_PROCESS_SHARED;
    // A system call alone, as the module's start may make no other.
    attribute.key = launcher_flag_key((uint32_t)sys_process_getpid());
    attribute.flags = flags;
    sys_event_flag_attribute_name_set(attribute.name, "csu_lnc");
    return attribute;
}

int launcher_flag_make(launcher_flag *flag)
{
    sys_event_flag_attribute_t attribute = attributes(FLAG_NEWLY_CREATED);
    return sys_event_flag_create(flag, &attribute, 0) == 0;
}

enum launcher_find launcher_flag_find(launcher_flag *flag)
{
    sys_event_flag_attribute_t attribute = attributes(FLAG_NOT_CREATE);
    const int answer = sys_event_flag_create(flag, &attribute, 0);
    if (answer == 0)
    {
        return LAUNCHER_FIND_FOUND;
    }
    return answer == NO_SUCH_FLAG ? LAUNCHER_FIND_MISSING : LAUNCHER_FIND_FAILED;
}

uint64_t launcher_flag_pattern(launcher_flag flag)
{
    u64 pattern = 0;
    return sys_event_flag_get(flag, &pattern) == 0 ? pattern : 0;
}

int launcher_flag_set(launcher_flag flag, uint64_t bits)
{
    return sys_event_flag_set(flag, bits) == 0;
}

void launcher_flag_wait_for_stop(launcher_flag flag, uint64_t microseconds)
{
    u64 pattern = 0;
    // The answer is a timeout most of the time, so it is ignored; the caller reads the pattern.
    sys_event_flag_wait(flag, LAUNCHER_FLAG_STOP, SYS_EVENT_FLAG_WAIT_OR, &pattern, microseconds);
}

void launcher_flag_drop(launcher_flag flag)
{
    sys_event_flag_destroy(flag);
}
