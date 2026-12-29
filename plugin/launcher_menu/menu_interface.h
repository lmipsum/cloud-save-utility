// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The save menu's view's own interface, which its module sets on the view as xmb_plugin sets its
 * 'XMB2' (paf::View::SetInterface) and the launcher gets from the view by its id
 * (plugin_GetInterface), as explore_plugin's and xmb_plugin's are got: what the launcher has the
 * view open other than its option menu.
 */

#ifndef CSU_MENU_INTERFACE_H
#define CSU_MENU_INTERFACE_H

/** The interface's id: "CSUT" in ASCII. */
#define MENU_INTERFACE_ID 0x43535554

/** The interface's entries. */
enum menu_interface_entry
{
    /**
     * The app's Copy or Copy Multiple in the Options menu of a save of the system's Saved Data
     * Utility, which the target names (local_menu.h; menu_interface_open).
     */
    MENU_INTERFACE_OPEN_LOCAL,
    /** The number of entries. */
    MENU_INTERFACE_ENTRIES
};

/**
 * An entry that opens a page for the view, in paf's job, once the launcher has saved the XMB's
 * state.
 * @param view the save menu's view
 * @return 1 once the view took it over, else 0
 */
typedef int (*menu_interface_open)(int view);

#endif
