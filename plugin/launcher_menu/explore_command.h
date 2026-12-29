// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * explore_plugin's interfaces (4.82/4.88), which its own code and the system's plugins call: of
 * interface 1, entry 6 runs an XMB command, as explore_plugin focuses a list dialog's first row
 * with "focus_segment_index -1 0" before it opens one (ELF 0x173ffc).
 */

#ifndef CSU_EXPLORE_COMMAND_H
#define CSU_EXPLORE_COMMAND_H

#include <stddef.h>
#include <stdint.h>

/** The interface most of explore_plugin's entries are in. */
#define EXPLORE_INTERFACE 1
/**
 * Interface 1's entry 1, the getter of explore_plugin's display table. Its descriptor tells where
 * explore_plugin's code is loaded (explore_code) and explore_plugin's TOC, which all its functions
 * share.
 */
#define EXPLORE_TABLE_GETTER_ENTRY 1

/**
 * One of explore_plugin's interfaces, a table of function descriptors.
 * @param id EXPLORE_INTERFACE, or another's id
 * @return NULL when explore_plugin is not loaded or has no interface of the id
 */
const void *const *explore_interface(int id);

/**
 * Where a function of explore_plugin's code is loaded (its run-time address), from its ELF
 * address. The function moved by as much as interface 1's entry 1 did, whose ELF address is
 * 0x31b14 (traced on 4.88). The caller checks the code there (firmware_code_check.h) before it
 * relies on it.
 * @param traced the function's ELF address
 * @return the run-time address; NULL when explore_plugin is not loaded or has no interface 1
 */
const uint32_t *explore_code(uint32_t traced);

/**
 * Hands explore_plugin an XMB command for its command runner, as explore_plugin's own scripts do.
 * Called from the launcher's thread (explore_command_wait.h) and from paf's job (the selection
 * page's first focus).
 * @param command the command; explore_plugin may read it after the call, so it must be a text that
 *        stays (not on the caller's stack)
 * @return 1 when explore_plugin took it; 0 when it is not loaded or its runner is busy
 */
int explore_command(const char *command);

#endif
