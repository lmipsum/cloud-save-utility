// SPDX-License-Identifier: GPL-3.0-or-later
// The launcher's lv2 event flag, which its module's stop finds by its IPC key: the one thing the
// module's start makes besides the thread. Cobra starts the module while the VSH mounts /dev_hdd0,
// before its heap and its files can be counted on, so the start writes no file and takes no heap
// block (launcher.c); the flag lives in the kernel, which the start reaches by system calls alone.
// Its key is the VSH process's own, and its pattern holds the thread's id and the stop's and the
// thread's marks (launcher_flag_rule.h).
//
// Each hold of the flag is a handle: the start's, which the thread takes over, and the stop's
// own. The flag and its key go with the last handle. A second load of the module while the first
// one's flag is there, as by a load from webMAN, makes no flag and no thread; its stop finds the
// first load's flag and has that thread end, joined before the stop returns, as any stop does.

#ifndef CSU_LAUNCHER_FLAG_H
#define CSU_LAUNCHER_FLAG_H

#include <stdint.h>

#include "launcher_flag_rule.h"

/** A handle to the flag. */
typedef uint32_t launcher_flag;

/**
 * Makes the flag, its pattern empty; fails when it is there already, as when the thread of a load
 * before, torn down by the app's uninstall, still waits with it for its stop.
 * @return whether it was made
 */
int launcher_flag_make(launcher_flag *flag);

/** A handle of the stop's own to the flag the start made. */
enum launcher_find launcher_flag_find(launcher_flag *flag);

/** The flag's pattern; empty when it cannot be read. */
uint64_t launcher_flag_pattern(launcher_flag flag);

/**
 * Sets bits of the pattern.
 * @return whether they were set
 */
int launcher_flag_set(launcher_flag flag, uint64_t bits);

/** Waits until the stop asks, or for so long. */
void launcher_flag_wait_for_stop(launcher_flag flag, uint64_t microseconds);

/** Gives the handle up. */
void launcher_flag_drop(launcher_flag flag);

#endif
