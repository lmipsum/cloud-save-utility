// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * How the launcher's thread tells that the app was uninstalled, which starts its teardown
 * (launcher_teardown.h): the app's uninstall asked (CSU_UNINSTALL_REQUEST), or the app's folder,
 * the launcher's file in it, was deleted. The launcher that runs stays in memory.
 */

#ifndef CSU_UNINSTALL_WATCH_H
#define CSU_UNINSTALL_WATCH_H

#include <stdint.h>

/** The app's folder's look-outs, for the app's uninstall. */
typedef struct
{
    /** Whether the app's folder was there once. */
    uint8_t seen_app;
    /** The looks in a row that missed it since; counts up to UNINSTALL_MISSING_ROUNDS. */
    uint8_t missing_rounds;
    /** Whether the app was uninstalled; it stays so. */
    uint8_t uninstalled;
} uninstall_watch;

/**
 * The app's folder missing for so many looks in a row means the app was deleted: one look that
 * fails, as under heavy disk use, does not.
 */
#define UNINSTALL_MISSING_ROUNDS 3

/**
 * One look at the app's folder and the uninstall's request. Reads no files: the launcher's thread
 * passes in what it saw.
 * @param watch the look-outs, updated
 * @param app_present whether the folder is there now
 * @param uninstall_requested whether the request is there now
 * @return 1 once the app was uninstalled, now or before; else 0
 */
int uninstall_watch_step(uninstall_watch *watch, int app_present, int uninstall_requested);

#endif
