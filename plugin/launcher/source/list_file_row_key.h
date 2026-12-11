// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The key of an app list's row by its place in the list, from the list file the app wrote: one
 * element a line, a view's rows in its Items in the order the XMB shows them.
 */

#ifndef CSU_LIST_FILE_ROW_KEY_H
#define CSU_LIST_FILE_ROW_KEY_H

#include <stddef.h>
#include <stdint.h>

/** Room for a row's key and its NUL; the app's keys are far shorter. */
#define LIST_FILE_ROW_KEY_BYTES 64

/**
 * The key of the row at a place of a list. Reads the list file; called from the launcher's thread
 * and from paf's job.
 * @param url the list's URL as explore_plugin's query names it: "xmb://localhost<file>#<view>",
 *        or "...#<view>.<key>" for a folder opened from a row of that view, whose own source the
 *        row's src attribute names
 * @param position the row's place, from 0
 * @param key receives the key, NUL-ended; LIST_FILE_ROW_KEY_BYTES
 * @return 1 when found, else 0
 */
int list_file_row_key(const char *url, int32_t position, char *key);

/**
 * How many rows a list has. Reads the list file; called from paf's job.
 * @param url the list's URL, as for list_file_row_key()
 * @return the count; -1 when the URL or the list file does not tell
 */
int32_t list_file_row_key_count(const char *url);

#endif
