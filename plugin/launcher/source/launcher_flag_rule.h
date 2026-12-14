// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The decisions that module_start, the launcher thread's wait for the XMB and module_stop take
 * from the launcher's event flag (launcher_flag.h): the flag's key, the layout of its pattern, and
 * each caller's next move. Pure functions, so that the host tests can pin them.
 */

#ifndef CSU_LAUNCHER_FLAG_RULE_H
#define CSU_LAUNCHER_FLAG_RULE_H

#include <stdint.h>

/** The thread's id, in the pattern's low 32 bits, which lv2's ids fit in. */
#define LAUNCHER_FLAG_THREAD_BITS 0xffffffffull
/**
 * Set by module_stop, or by module_start when the thread's id does not fit: the thread tears all
 * down and ends.
 */
#define LAUNCHER_FLAG_STOP (1ull << 32)
/**
 * Set by the thread as its last step: after it, the thread only returns out of the module's code,
 * which module_stop's join waits for.
 */
#define LAUNCHER_FLAG_ENDED (1ull << 33)

/**
 * The flag's IPC key: "CSUL" in the high half, the VSH process's id in the low half. module_start
 * and module_stop run in the same VSH process, so both come to the same key. The VSH that a game's
 * exit starts anew has another id, so a flag that the earlier VSH process left, should lv2 keep
 * it, never blocks a start.
 * @param process the VSH process's id
 */
uint64_t launcher_flag_key(uint32_t process);

/** What the module's start does once it tried to make the flag and the thread. */
enum launcher_start
{
    /** No flag: no thread was made, and a stop finds nothing. */
    LAUNCHER_START_NOTHING,
    /** No thread: the flag goes again. */
    LAUNCHER_START_DROP_FLAG,
    /** The thread's id does not fit the flag: the thread is stopped at once and joined, and the
     * flag goes with the thread's hold. */
    LAUNCHER_START_STOP_THREAD,
    /** The thread runs; its id goes into the flag. */
    LAUNCHER_START_RUNNING,
};

/**
 * What module_start does once it tried to make the flag and the thread; it runs before the XMB is
 * up, on Cobra's thread.
 * @param flag_made whether the flag was made
 * @param thread_made whether the thread was made
 * @param thread the thread's id, when made
 */
enum launcher_start launcher_start_rule(int flag_made, int thread_made, uint64_t thread);

/** What the launcher's thread does after one look while it waits for the XMB and the disk. */
enum launcher_wait
{
    /** The stop asked: the thread ends, having done nothing. */
    LAUNCHER_WAIT_STOPPED,
    /** Both are there: the thread starts its work. */
    LAUNCHER_WAIT_READY,
    /** It waits on. */
    LAUNCHER_WAIT_ON,
};

/**
 * What the launcher's thread does after one look while it waits, before the XMB is up, for the XMB
 * and the disk; a stop asked for wins over both.
 * @param pattern the flag's pattern
 * @param xmb_up whether explore_plugin is loaded
 * @param disk_ready whether a look at the disk worked
 */
enum launcher_wait launcher_wait_rule(uint64_t pattern, int xmb_up, int disk_ready);

/** What the module's stop found when it looked for the flag. */
enum launcher_find
{
    /** module_stop holds a handle to the flag now. */
    LAUNCHER_FIND_FOUND,
    /** There is none: no thread of this load runs. */
    LAUNCHER_FIND_MISSING,
    /** lv2 gave no answer either way, as with no room for a handle: module_stop looks again. */
    LAUNCHER_FIND_FAILED,
};

/** What the module's stop does after one look. */
enum launcher_stop
{
    /** No thread of this load runs. */
    LAUNCHER_STOP_NOTHING,
    /** module_stop looks for the flag again, or the thread has not ended yet. */
    LAUNCHER_STOP_WAIT,
    /** The thread set LAUNCHER_FLAG_ENDED: module_stop joins it, which waits until the thread left
     * the module's code. */
    LAUNCHER_STOP_JOIN,
};

/**
 * What module_stop does after one look, on Cobra's thread.
 * @param find what module_stop found
 * @param pattern the flag's pattern when found; unused otherwise
 */
enum launcher_stop launcher_stop_rule(enum launcher_find find, uint64_t pattern);

/**
 * Whether module_stop asked the thread to end: the thread then tears down, or leaves its wait, and
 * ends. The thread may give its own handle up as it ends, because module_stop holds a handle of its
 * own until it joined the thread.
 * @param pattern the flag's pattern
 */
int launcher_stop_asked(uint64_t pattern);

#endif
