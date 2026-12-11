// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The logged-in user's saves on this PS3, or a USB device's, for a copy of some of them to the
 * cloud: the save folders of their savedata folder, as save_batch.h holds saves. One is selectable
 * once the system's list showed it (select_made_rows.h) or its database listed it (save_query.h),
 * and its size, its date and whether it can be copied are the system's row's or database's then
 * (select_page.c), as the Saved Data Utility's Copy Multiple has them, so that the selection page
 * opens without reading each save folder first, which is slow on a USB device. A Copy's single
 * save is read from its files, as no list shows it first.
 *
 * The functions read files in the caller's thread; the save menu calls them in paf's job.
 */

#ifndef CSU_LOCAL_SAVES_H
#define CSU_LOCAL_SAVES_H

#include <stddef.h>
#include <stdint.h>

#include "save_batch.h"

/**
 * The saves of a savedata folder in the folder's order, by their folders' names alone: every
 * folder of a name a save folder can have but the app's own save (save_folder_is_app_save), none
 * selected, each unseen until the selection list shows it, without a title or a size, none locked
 * yet.
 * @param savedata the savedata folder's path
 * @return on the VSH's heap (save_batch_free); NULL when the folder cannot be read or has no save
 */
save_batch *local_saves_of(const char *savedata);

/**
 * The save of a name in a savedata folder alone, read from its files, selected unless it is
 * locked: the save of a Copy, which no list shows first. It cannot be copied, and is locked, when
 * its PARAM.SFO cannot be read as one (a broken save), when it has the attribute that forbids
 * copying it (CELL_SAVEDATA_ATTR_NODUPLICATE).
 * @param savedata the savedata folder's path
 * @param name the save folder's name
 * @return on the VSH's heap (save_batch_free); NULL when the folder has no save of the name, or
 *         the name is the app's own save
 */
save_batch *local_saves_of_save(const char *savedata, const char *name);

/**
 * The game's title a save of a savedata folder has in its PARAM.SFO, for the one save a copy's
 * question shows.
 * @param savedata the savedata folder's path
 * @param name the save folder's name
 * @param title receives the title, NUL-ended
 * @param room the title's room; a longer title is cut
 * @return its bytes; 0, and the title empty, when the save has none
 */
size_t local_saves_title_of(const char *savedata, const char *name, char *title, size_t room);

/**
 * A file's share of a save's size as the Saved Data Utility shows it, whose row of a save counts
 * each file in whole kilobytes (measured: 2740 + 32768 + 13381 + 2048 bytes show as 51 KB).
 */
uint32_t local_saves_file_kilobytes(uint64_t bytes);

/**
 * The room for a save's date, UTF-8 with its NUL: the system's form of one ("%c") takes about 20.
 */
#define LOCAL_SAVES_DATE_BYTES 40

/**
 * Sets the date of a save of a batch local_saves_of() made, as the system's row shows it; a longer
 * one is cut.
 * @param batch a batch of local_saves_of, which has room for each save's date
 * @param save the save's index in the batch; one out of range is ignored
 * @param date UTF-8, NUL-ended
 */
void local_saves_set_date(save_batch *batch, uint32_t save, const char *date);

#endif
