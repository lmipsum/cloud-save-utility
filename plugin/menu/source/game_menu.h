// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The save menu's actions for one of the app's game folder rows, which take all of the game's
 * saves in the cloud at once.
 */

#ifndef CSU_GAME_MENU_H
#define CSU_GAME_MENU_H

#include "menu_finish.h"
#include "menu_rows.h"
#include "menu_target.h"

/**
 * Runs a game folder's action, the option menu closed already: Copy chooses where the game's
 * saves go, then has the app copy them (batch_menu.h); Delete first shows a notice for each save
 * the logged-in user has, which it leaves out (batch_menu_delete_game), then asks of the rest,
 * then has the app delete them in the cloud; Information shows the folder's information page.
 * Runs in paf's job.
 * @param view the save menu's view
 * @param action the row's action; any other than these only closes the menu
 * @param target the folder's, a ROW_INDEX_RECORD_GAME record
 * @return how the menu ends; MENU_END_PAGE_OPEN while a page shows
 */
enum menu_end game_menu_run(int view, enum menu_action action, const menu_target *target);

#endif
