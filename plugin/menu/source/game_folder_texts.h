// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The texts the save menu shows of one of the app's game folder rows: its count of saves, as
 * explore_plugin words a folder's, and the delete page's texts with the question of its saves in
 * the cloud, for the game's delete (game_menu.h) and for the saves a delete's notices leave
 * (batch_menu.h).
 */

#ifndef CSU_GAME_FOLDER_TEXTS_H
#define CSU_GAME_FOLDER_TEXTS_H

#include <stdint.h>

#include "delete_page.h"
#include "menu_target.h"

/**
 * The count's line from the row's count field, as explore_plugin words a folder's count of saves:
 * "%1 Save" or "%1 Saves".
 * @param count the count in digits; any other text leaves the line empty
 * @param units receives it, NUL-ended; WIDGET_TEXT_UNITS
 * @return 1 when count is a count, else 0
 */
int game_folder_texts_count(const char *count, unsigned short *units);

/**
 * The count's line of a number of saves, as game_folder_texts_count words it.
 * @param count the number of saves
 * @param units receives it, NUL-ended; WIDGET_TEXT_UNITS
 */
void game_folder_texts_count_number(uint32_t count, unsigned short *units);

/**
 * The delete page's texts for a game's saves: the game where the system has the save's title, the
 * count on the line under it, where the save's date is; a game has no one date or size.
 * @param target the game folder's row
 * @param count_units the count's line, which the values point into; NULL leaves the line empty
 * @param values receives the texts, DELETE_PAGE_TEXTS
 */
void game_folder_texts_delete_page(const menu_target *target, const unsigned short *count_units,
                                   delete_page_value *values);

/** The question whether to delete a game's saves; the system has none for all of them. */
const unsigned short *game_folder_texts_delete_question(void);

#endif
