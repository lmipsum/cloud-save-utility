// SPDX-License-Identifier: GPL-3.0-or-later
// The app's results, shown as the XMB's notifications, in the system's words where it has them.

#ifndef CSU_NOTICES_H
#define CSU_NOTICES_H

#include <stdint.h>

// The app writes its results to CSU_NOTIFY_REQUEST (csu_paths.h), a notification a line; a
// {plugin:label} part stands for that plugin's text in the system's language.
// How much of the file the caller holds; more is left out.
#define NOTICES_BYTES 1024

/**
 * Takes the app's results from their file, which tells the app they are taken, after those taken
 * before.
 * @param notices the results taken so far, NOTICES_BYTES
 * @param size their bytes; grows by those taken now
 */
void notices_take(char *notices, uint64_t *size);

/** Shows results, a notification a line. */
void notices_show(const char *notices, uint64_t size);

#endif
