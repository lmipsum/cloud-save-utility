// SPDX-License-Identifier: GPL-3.0-or-later
// How the launcher's thread tells that the app's uninstall removed the installed launcher, which
// starts its teardown (launcher_teardown.h): the launcher that runs stays in memory.

#ifndef CSU_UNINSTALL_WATCH_H
#define CSU_UNINSTALL_WATCH_H

#include <stdint.h>

/** The installed launcher's look-outs, for the app's uninstall. */
typedef struct
{
    /** Whether the installed launcher was there once. */
    uint8_t seen_installed;
    /** The looks in a row that missed it since. */
    uint8_t missing_rounds;
    /** Whether the uninstall removed it; it stays so. */
    uint8_t uninstalled;
} uninstall_watch;

/** The installed launcher missing for so many looks in a row means the app's uninstall removed
 * it: one look that fails, as under heavy disk use, does not. */
#define UNINSTALL_MISSING_ROUNDS 3

/**
 * One look at the installed launcher.
 * @param installed whether it is there now
 * @return whether the app's uninstall removed it, now or before
 */
int uninstall_watch_step(uninstall_watch *watch, int installed);

#endif
