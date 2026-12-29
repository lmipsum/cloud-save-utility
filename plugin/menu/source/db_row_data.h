// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What a row of the system's database tells of its save, as explore_plugin's list dialog hands the
 * row's data to its callbacks: its attributes by their keys, as ps3_savedata_plugin reads them;
 * and the row's widget built and let go through the data, as ps3_savedata_plugin has them
 * (ELF addresses below; firmware not recorded). The data is the list dialog's: these run in paf's
 * job, in its callbacks.
 */

#ifndef CSU_DB_ROW_DATA_H
#define CSU_DB_ROW_DATA_H

#include <stddef.h>
#include <stdint.h>

/**
 * A text attribute of a row's data, UTF-8, which lasts as long as the row's data.
 * @param item_data the row's data
 * @param key the attribute's key (savedata_keys.h)
 * @return NULL when the data has none of the key
 */
const char *db_row_data_text(void *item_data, const char *key);

/**
 * A number attribute of a row's data, its first word, as ps3_savedata_plugin reads one (its
 * 0x51828), such as a user row's user.id.
 * @param item_data the row's data
 * @param key the attribute's key
 * @param value receives the number
 * @return 1 when read; 0 when the data has none of the key
 */
int db_row_data_word(void *item_data, const char *key, int32_t *value);

/**
 * When the save was stored, as the system shows it on its pages: its database's time, UTC, in the
 * console's time zone and the system's form of a date and time (paf::DateTime::Format "%c").
 * @param item_data the row's data
 * @param units receives it, UTF-16, NUL-ended
 * @param room units' count
 * @return 1 when written; 0 when the data has no valid time, and the units are empty
 */
int db_row_data_date(void *item_data, unsigned short *units, size_t room);

/**
 * The save's size in kilobytes, as its database has it (Common.size).
 * @param item_data the row's data
 * @param kilobytes receives the size; left as it was without one
 * @return 1 when read; 0 when the data has none
 */
int db_row_data_kilobytes(void *item_data, uint32_t *kilobytes);

/**
 * Whether the save cannot be copied, as ps3_savedata_plugin's Copy Multiple tells (its 0x13430):
 * its game forbids it (the attribute's lowest bit), or the save is broken.
 */
int db_row_data_cannot_copy(void *item_data);

/**
 * Builds a save's row of the user's saves as ps3_savedata_plugin's row callback does (its
 * 0x206d4): for a row of the savedata classes, through its data's interface 0x5f4253f120862463:
 * vtable +0x38, then +8 with the row's PhXmItem, the view's heap and the pool its icon is made in
 * (explore_plugin's list-dialog builder, its ELF 0x11f2d0).
 * @param item_data the row's data
 * @param item the row's PhXmItem
 * @param heap the view's image heap (flow_image_heap)
 * @param pool the surface pool the row's icon is made in (flow_image_pool)
 * @return 1 when built; 0 when the row is of no savedata class, and is left as it is
 */
int db_row_data_build(void *item_data, void *item, void *heap, void *pool);

/**
 * Lets a built row go, as ps3_savedata_plugin's row callback does (its 0x20600).
 * @param built the row's built part, as the list dialog's row-gone callback hands it; NULL for none
 * @param item the row's PhXmItem
 */
void db_row_data_release(void *built, void *item);

/**
 * Tells a save's row it has the focus, as ps3_savedata_plugin's focus callback does: through the
 * interface db_row_data_build() builds it with, vtable +0x24. Without the interface nothing
 * happens.
 * @param item_data the row's data
 * @param item the row's PhXmItem
 */
void db_row_data_focus_in(void *item_data, void *item);

/**
 * Tells a save's row it lost the focus, as db_row_data_focus_in() does, through vtable +0x28.
 * @param item_data the row's data
 * @param item the row's PhXmItem
 */
void db_row_data_focus_out(void *item_data, void *item);

#endif
