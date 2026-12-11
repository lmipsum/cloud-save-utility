// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The app's results, shown as the XMB's notifications. The app appends them to
 * CSU_NOTIFY_REQUEST (csu_paths.h), one notification per line, each after the app's name; the
 * launcher's thread takes and shows them.
 */

#ifndef CSU_APP_NOTICES_H
#define CSU_APP_NOTICES_H

#include <stdint.h>

/** How much of the file the caller holds; more is left out. */
#define APP_NOTICES_BYTES 1024

/**
 * Appends the app's results from their file to those taken before, then deletes the file, which
 * tells the app they were taken. From the launcher's thread.
 * @param notices the results taken so far; APP_NOTICES_BYTES bytes
 * @param size their bytes; grows by those taken now
 */
void app_notices_take(char *notices, uint64_t *size);

/**
 * Shows results, one notification per line, each cut to what the system takes. From the
 * launcher's thread, once the user is back on the XMB.
 * @param notices the results, not NUL-ended
 * @param size their bytes
 */
void app_notices_show(const char *notices, uint64_t size);

#endif
