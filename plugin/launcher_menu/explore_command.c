// SPDX-License-Identifier: GPL-3.0-or-later
#include "explore_command.h"

#include <stddef.h>

#include "paf.h"
#include "vsh_plugins.h"

/** Interface 1's entry that runs an XMB command. */
#define EXEC_COMMAND_ENTRY 6
/** Interface 1's entry 1's code, at its ELF address (traced on 4.88). */
#define TABLE_GETTER_TRACED 0x31b14u

const void *const *explore_interface(int id)
{
    const int explore = View_Find(VSH_EXPLORE_PLUGIN);
    return explore != 0 ? (const void *const *)plugin_GetInterface(explore, id) : NULL;
}

const uint32_t *explore_code(uint32_t traced)
{
    const void *const *entries = explore_interface(EXPLORE_INTERFACE);
    // A function pointer is its descriptor, whose first word is the code.
    const uint32_t *entry =
        entries != NULL ? (const uint32_t *)entries[EXPLORE_TABLE_GETTER_ENTRY] : NULL;
    return entry != NULL ? (const uint32_t *)(uintptr_t)(traced + entry[0] - TABLE_GETTER_TRACED)
                         : NULL;
}

int explore_command(const char *command)
{
    typedef int (*exec_command)(const char *command, void *callback, int argument);
    const void *const *entries = explore_interface(EXPLORE_INTERFACE);
    const exec_command exec =
        entries != NULL ? (exec_command)entries[EXEC_COMMAND_ENTRY] : (exec_command)NULL;
    return exec != NULL && exec(command, NULL, 0) != 0;
}
