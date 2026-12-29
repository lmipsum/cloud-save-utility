// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The look explore_plugin (traced on 4.88; ELF addresses) gives its lists while its own options
 * menu is open over a row. As the menu opens (0x4ed74), the focused entry's flag 0x40 is set and
 * every list of the entry takes its form anew (0x4a214, each category's vtable slot 0x3c, 0x6cb44):
 * the focused row's item grows with the dark plane behind it, the other rows dim, and the XMB's
 * backdrop dims (xmb_plugin's XMB2 entry 7, 0x10 / 0x30). As the menu closes (0x501e8), the flags
 * 0x1c0 are cleared and the lists take their form anew. explore_plugin does neither for a menu it
 * did not open itself, so the plugins do both here. The code of 0x4a214 is checked before each
 * call (firmware_code_check.h); on other code the look is left out.
 *
 * The entry is kept in the file CSU_MENU_LOOK from the show to the hide, as either module may close
 * the menu: the launcher opens it, the save menu's view or the launcher's recovery closes it.
 */

#ifndef CSU_EXPLORE_MENU_LOOK_H
#define CSU_EXPLORE_MENU_LOOK_H

/**
 * Gives the focused entry's lists explore_plugin's menu look, as the option menu opens. In paf's
 * job, as it calls explore_plugin's list code.
 */
void explore_menu_look_show(void);

/**
 * Takes the menu look off the entry given it, as explore_plugin's menu close does, without its
 * focus change: the caller gives the input back itself. An entry explore_plugin has dropped
 * meanwhile is not touched; without a look shown, nothing happens. It calls explore_plugin's list
 * code, so it belongs in paf's job; the launcher's recovery reaches it on its own thread only after
 * explore_menu_look_drop, when no look is left.
 */
void explore_menu_look_hide(void);

/**
 * Clears the menu's flags of the entry given the look, without its lists' form anew: recovery runs
 * on the launcher's thread, outside paf's job, where explore_plugin's lists must not be changed.
 * The lists take their form again as explore_plugin next gives them one, as the focus moves.
 */
void explore_menu_look_drop(void);

#endif
