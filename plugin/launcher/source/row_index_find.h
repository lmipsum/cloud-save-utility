// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Which of the app's XMB rows an item is, by the app's row index of a list folder
 * (CSU_ROWS_FILE_NAME, row_index_record.h): the row whose title and description are the item's, and
 * whose key is the item's row's where several rows have those.
 */

#ifndef CSU_ROW_INDEX_FIND_H
#define CSU_ROW_INDEX_FIND_H

/**
 * The record of the one game or save row with this title and description, in one pass over the
 * index: the one row of those texts, or where several have them, the one of these of the key.
 * Reads the index file; called from the launcher's thread and from paf's job.
 * @param rows the row index's path
 * @param title the item's title, UTF-8
 * @param info the item's description, UTF-8
 * @param key the row's key; NULL when not known
 * @return a copy of the record as the index has it, NUL-ended, on the VSH's heap (vsh_delete);
 *         NULL when no row, or several and not one of them of the key, match, or the index
 *         cannot be read
 */
char *row_index_find(const char *rows, const char *title, const char *info, const char *key);

#endif
