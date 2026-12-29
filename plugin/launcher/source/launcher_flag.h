// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The launcher's lv2 event flag, through which module_start, the launcher's thread and module_stop
 * meet; module_stop finds it by its IPC key. Besides the thread, the flag is the only thing
 * module_start makes. Cobra calls module_start as the VSH mounts /dev_hdd0, before the VSH's heap
 * and files can be counted on, so module_start writes no file and takes no heap block
 * (launcher.c). The flag lives in the kernel, which module_start reaches by system calls alone.
 * The flag's key is derived from the VSH process's id; its pattern holds the thread's id and the
 * marks that module_stop and the thread set (launcher_flag_rule.h).
 *
 * Each hold of the flag is a handle: module_start's, which the thread takes over, and module_stop's
 * own. lv2 destroys the flag and frees its key with the last handle. A second load of the module
 * while the first load's flag exists, as by a load from webMAN, makes no flag and no thread. Its
 * module_stop finds the first load's flag and has that thread end, and joins it before returning,
 * as any module_stop does.
 */

#ifndef CSU_LAUNCHER_FLAG_H
#define CSU_LAUNCHER_FLAG_H

#include <stdint.h>

#include "launcher_flag_rule.h"

/** A handle to the flag. */
typedef uint32_t launcher_flag;

/**
 * Makes the flag with an empty pattern. Called by module_start on Cobra's thread before the XMB is
 * up: it uses system calls only.
 * @param flag receives the handle when the flag was made
 * @return 1 when the flag was made; 0 when it exists already, as when the thread of an earlier
 *         load, torn down by the app's uninstall, still waits on it for its module_stop
 */
int launcher_flag_make(launcher_flag *flag);

/**
 * Gets module_stop its own handle to the flag module_start made. Called by module_stop on Cobra's
 * thread.
 * @param flag receives the handle when found
 * @return LAUNCHER_FIND_FOUND, LAUNCHER_FIND_MISSING when no flag has the key, or
 *         LAUNCHER_FIND_FAILED for any other lv2 error
 */
enum launcher_find launcher_flag_find(launcher_flag *flag);

/**
 * Reads the flag's pattern; called by module_start, the launcher's thread and module_stop.
 * @return the pattern; 0 when it cannot be read
 */
uint64_t launcher_flag_pattern(launcher_flag flag);

/**
 * Sets bits of the pattern: module_start sets the thread's id or LAUNCHER_FLAG_STOP, module_stop
 * sets LAUNCHER_FLAG_STOP, and the launcher's thread sets LAUNCHER_FLAG_ENDED.
 * @param flag the handle
 * @param bits the bits to OR into the pattern
 * @return 1 when they were set, else 0
 */
int launcher_flag_set(launcher_flag flag, uint64_t bits);

/**
 * Blocks the launcher's thread until LAUNCHER_FLAG_STOP is set or the time is up. Only the
 * launcher's thread waits: lv2 refuses to destroy a flag that someone waits on, so module_stop
 * polls instead.
 * @param flag the handle
 * @param microseconds the longest wait; 0 waits without end
 */
void launcher_flag_wait_for_stop(launcher_flag flag, uint64_t microseconds);

/** Gives the handle up; lv2 destroys the flag with its last handle. */
void launcher_flag_drop(launcher_flag flag);

#endif
