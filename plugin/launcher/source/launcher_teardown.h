// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The launcher's teardown, for its module's stop as for the app's uninstall: the steps in their
 * order, and when each one's wait is over. The thread does each step's work (launcher.c); this
 * only follows what it saw. Nothing gives up: a step that waits long is reported once, and waits
 * on, as Cobra unloads the module as soon as its stop returns.
 */

#ifndef CSU_LAUNCHER_TEARDOWN_H
#define CSU_LAUNCHER_TEARDOWN_H

#include <stdint.h>

/** The steps, in their order. */
enum teardown_step
{
    /** Until paf ran the handlers handed, such as a load or an unload of the view under way. */
    TEARDOWN_MENU_SETTLE,
    /** The save menu, when its view is loaded, closes as the recovery closes it. */
    TEARDOWN_MENU_CLOSE,
    /** The view's release is taken, or the view unloaded; webMAN's proxy's view is unloaded too. */
    TEARDOWN_MENU_UNLOAD,
    /** Until the view is gone and paf ran its handlers, the unload of webMAN's proxy's as well. */
    TEARDOWN_MENU_GONE,
    /** Until the Saved Data Utility hook is taken away. */
    TEARDOWN_HOOK,
    /** Until the info panel's timer and the cancel hint's are gone. */
    TEARDOWN_TIMERS,
    /** Until paf ran every handler handed. */
    TEARDOWN_HANDLERS,
    /** Nothing of the module's code runs any more but the thread's. */
    TEARDOWN_DONE,
};

/** What the thread saw this round. */
typedef struct
{
    /** Whether the save menu's view is loaded. */
    uint8_t menu_loaded;
    /** paf's handlers handed and not run yet. */
    uint32_t pending_handlers;
    /** Whether the hook is taken away, or none was made. */
    uint8_t hook_released;
    /** Whether the info panel's and the cancel hint's timers are gone. */
    uint8_t timers_gone;
} teardown_seen;

/** Where the teardown is, and since when. */
typedef struct
{
    enum teardown_step step; ///< The step the teardown is at.
    uint64_t since;          ///< The system time the step began at, in microseconds.
    uint8_t reported;        ///< Whether the step's long wait was reported already.
} launcher_teardown;

/** Waits longer than this are reported, in microseconds. */
#define TEARDOWN_REPORT_MICROSECONDS 2000000u

/**
 * Sets the teardown to its first step.
 * @param teardown the teardown to set
 * @param now the system time, in microseconds (sysGetSystemTime)
 */
void launcher_teardown_start(launcher_teardown *teardown, uint64_t now);

/**
 * Goes on from the step whose work the thread did this round, once what it waits for is seen.
 * @param teardown the teardown, moved to its next step when the current one's wait is over
 * @param seen what the launcher's thread saw this round
 * @param now the system time, in microseconds (sysGetSystemTime)
 * @param slow receives 1 the first time the step has waited longer than
 *        TEARDOWN_REPORT_MICROSECONDS, else 0
 * @return the step now
 */
enum teardown_step launcher_teardown_step(launcher_teardown *teardown, const teardown_seen *seen,
                                          uint64_t now, int *slow);

#endif
