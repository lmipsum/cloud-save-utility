// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Opening the save menu for one of the app's rows. Triangle on a row with options (a save, a game
 * folder, or the saves in the cloud) opens it; so does the app's Copy or Copy Multiple in the
 * Options menu of the Saved Data Utility's Local Storage.
 */

#ifndef CSU_ITEM_MENU_H
#define CSU_ITEM_MENU_H

#include "launcher_state.h"
#include "menu_target.h"
#include "xmb_view.h"

/**
 * Opens the save menu for a row record: leaves it as the menu's target (CSU_MENU_TARGET) and loads
 * the menu's view.
 *
 * Runs in two contexts: on the launcher's thread, through item_menu_open_for_focused_item after a
 * Triangle press; and in paf's job, from the hooked push of a row in the Saved Data Utility's
 * Options menu (sdu_options_hook.c) when the user presses the app's Copy or Copy Multiple. The two
 * may ask at once, so only the context that takes the state's menu_opening claim
 * (item_menu_rule.h) checks, writes the target and asks for the load; it gives the claim back
 * whatever came of it. The other gets 0 at once, as for a menu that is open or loading already.
 * @param state the launcher's state, which counts the load's handler and holds the claim
 * @param place where the row's list is (menu_target.h)
 * @param shown the view the row's list shows; XMB_VIEW_UNKNOWN letters when not known
 * @param folder the list folder the menu reads the row's lists from (menu_target.h)
 * @param record the row's record, NUL-ended, as the list folder's index has it
 * @return 1 when the view's load was asked for; 0 when the other context holds the claim, the
 *         menu is open or loading already, or the target could not be written or the load not
 *         asked for (the target is deleted again then)
 */
int item_menu_open_for_record(launcher_state *state, enum menu_place place, xmb_view shown,
                              const char *folder, const char *record);

/**
 * Opens the save menu for the XMB item the user is on, when it is one of the app's rows with an
 * options menu; on any other item, or with the menu open already, nothing happens. From the
 * launcher's thread, on a Triangle press (launcher.c).
 * @param state the launcher's state, which counts the load's handler
 */
void item_menu_open_for_focused_item(launcher_state *state);

#endif
