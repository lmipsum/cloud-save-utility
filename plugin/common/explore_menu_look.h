// SPDX-License-Identifier: GPL-3.0-or-later
// The look explore_plugin (4.88) gives its lists while its own options menu is open over a row: as
// the menu opens (0x4ed74), the focused entry's flag 0x40 is set and every list of the entry takes
// its form anew (0x4a214, each category's vtable slot 0x3c, 0x6cb44): the focused row's item grown
// with the dark plane behind it, the other rows dimmed, the XMB's backdrop dimmed (xmb_plugin's
// XMB2 entry 7, 0x10 / 0x30). As the menu closes (0x501e8), the flags 0x1c0 are cleared and the
// lists take their form anew. explore_plugin does neither for a menu it did not open itself.
// The entry is kept in a file from the show to the hide, as the menu's two modules both close it.

#ifndef CSU_EXPLORE_MENU_LOOK_H
#define CSU_EXPLORE_MENU_LOOK_H

/** Gives the focused entry's lists explore_plugin's menu look, as the option menu opens. */
void explore_menu_look_show(void);

/**
 * Takes the menu look off the entry given it, as explore_plugin's menu close does, without its
 * focus change: the caller gives the input back itself. An entry explore_plugin has dropped
 * meanwhile is not touched; without a look shown, nothing happens.
 */
void explore_menu_look_hide(void);

/**
 * Clears the menu's flags of the entry given the look, without its lists' form anew: recovery runs
 * on the launcher's thread, outside paf's job, where explore_plugin's lists must not be changed.
 * The lists take their form again as explore_plugin next gives them one, as the focus moves.
 */
void explore_menu_look_drop(void);

#endif
