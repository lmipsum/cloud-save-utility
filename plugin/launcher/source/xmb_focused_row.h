// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The app's XMB row the user is on, as the save menu's target (menu_target.h) names it. Each
 * function reads explore_plugin's lists and the app's list and index files. They are called in
 * paf's job (the info panel's timer, the save menu's view's load handler) and from the launcher's
 * thread (Triangle, item_menu.c).
 */

#ifndef CSU_XMB_FOCUSED_ROW_H
#define CSU_XMB_FOCUSED_ROW_H

#include "menu_target.h"
#include "xmb_view.h"

/**
 * The app's index record of the focused row of a list: the one row of the item's title and
 * description, or, where several rows have those, the one of the key the list's file has at the
 * row's place; the list's file and the index are read once each.
 * @param list the PhXmList the user is on
 * @param item its focused PhXmItem
 * @return on the VSH's heap (vsh_delete); NULL when none or still several match
 */
char *xmb_focused_row_find(const void *list, void *item);

/**
 * The target's parts for the XMB item the user is on.
 * @param place receives where the item's list is
 * @param shown receives the view that list shows
 * @param folder receives the list folder whose index has the row; MENU_TARGET_FOLDER_BYTES
 * @return the row's record as the app's index has it, on the VSH's heap (vsh_delete); NULL when
 *         the item is none of the app's rows the index has
 */
char *xmb_focused_row_record(enum menu_place *place, xmb_view *shown, char *folder);

/**
 * Whether the XMB is still on the target's row, where it was: explore_plugin may have opened
 * or closed a folder since the target was written. Reads the target's file too.
 * @return 1 when it is, else 0
 */
int xmb_focused_row_is_target(void);

#endif
