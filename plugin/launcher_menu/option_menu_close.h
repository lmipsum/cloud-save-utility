// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Closing the save menu's option menu from whichever of its levels is open, the same way for every
 * path that ends the menu.
 */

#ifndef CSU_OPTION_MENU_CLOSE_H
#define CSU_OPTION_MENU_CLOSE_H

/**
 * Closes the open submenus, the deepest first as O closes them, then the menu, and takes
 * explore_plugin's menu look off the row (explore_menu_look.h). In paf's job, or on the launcher's
 * thread by its recovery of a stuck view.
 * @param view the save menu's view
 * @return OptionMenu_Close's result: 0 when it closed
 */
int option_menu_close(int view);

#endif
