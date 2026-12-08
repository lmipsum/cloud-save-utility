// SPDX-License-Identifier: GPL-3.0-or-later
// What the launcher's module start, its thread's first wait and its stop decide from the
// launcher's event flag (launcher_flag.h): its key, its pattern's layout, and each one's next move.

#ifndef CSU_LAUNCHER_FLAG_RULE_H
#define CSU_LAUNCHER_FLAG_RULE_H

#include <stdint.h>

/** The thread's id, in the pattern's low 32 bits, which lv2's ids fit in. */
#define LAUNCHER_FLAG_THREAD_BITS 0xffffffffull
/** Set by the module's stop: the thread tears all down and ends. */
#define LAUNCHER_FLAG_STOP (1ull << 32)
/** Set by the thread last: it then only leaves the module's code, which the stop's join waits
 * for. */
#define LAUNCHER_FLAG_ENDED (1ull << 33)

/**
 * The flag's IPC key: "CSUL" over the VSH process's id. The module's start and its stop run in
 * the same VSH process, so both come to the same key; the VSH a game's exit starts anew has
 * another id, so a flag the process before left, should lv2 keep it, never blocks a start.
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
 * @param flag_made whether the flag was made
 * @param thread_made whether the thread was made
 * @param thread its id
 */
enum launcher_start launcher_start_rule(int flag_made, int thread_made, uint64_t thread);

/** What the thread does after one look while it waits for the XMB and the disk. */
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
 * @param pattern the flag's
 * @param xmb_up whether explore_plugin is loaded
 * @param disk_ready whether a look at the disk worked
 */
enum launcher_wait launcher_wait_rule(uint64_t pattern, int xmb_up, int disk_ready);

/** What the module's stop found when it looked for the flag. */
enum launcher_find
{
    /** It holds the flag now. */
    LAUNCHER_FIND_FOUND,
    /** There is none: no thread of this load runs. */
    LAUNCHER_FIND_MISSING,
    /** lv2 gave no answer either way, as with no room for a handle: it looks again. */
    LAUNCHER_FIND_FAILED,
};

/** What the module's stop does after one look. */
enum launcher_stop
{
    /** No thread of this load runs. */
    LAUNCHER_STOP_NOTHING,
    /** It looks for the flag again, or the thread has not ended yet. */
    LAUNCHER_STOP_WAIT,
    /** The thread ended: it is joined, which waits until it left the module's code. */
    LAUNCHER_STOP_JOIN,
};

/**
 * @param find what the stop found
 * @param pattern the flag's, when found
 */
enum launcher_stop launcher_stop_rule(enum launcher_find find, uint64_t pattern);

/**
 * Whether the stop asked: the thread then tears down, or leaves its wait, and may end, as the stop
 * holds the flag itself until it joined the thread; so the thread gives its own hold up as it ends.
 */
int launcher_stop_asked(uint64_t pattern);

#endif
