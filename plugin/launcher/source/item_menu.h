// SPDX-License-Identifier: GPL-3.0-or-later
// Triangle on one of the app's rows with options, a save's, a game folder's or the saves in the
// cloud's, opens the save menu for that row; so does the app's Copy in the Saved Data Utility's
// Options of its Local Storage.

#ifndef CSU_ITEM_MENU_H
#define CSU_ITEM_MENU_H

#include "launcher_state.h"
#include "menu_target.h"
#include "xmb_view.h"

/**
 * Opens the save menu for a row record: leaves it as the menu's target and loads the menu's view.
 * @param state the launcher's state, which counts the load's handler
 * @param folder the list folder the menu reads the row's lists from (menu_target.h)
 * @return 0 when the menu is open or loading already, or the target or the load failed
 */
int item_menu_open_for_record(launcher_state *state, enum menu_place place, xmb_view shown,
                              const char *folder, const char *record);

/**
 * Opens the save menu for the XMB item the user is on, when it is one of the app's rows with an
 * options menu; on any other item, or with the menu open already, nothing happens.
 */
void item_menu_open_for_focused_item(launcher_state *state);

#endif
