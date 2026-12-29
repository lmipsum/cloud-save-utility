// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The save menu's view cannot unload itself from within its own handlers; the launcher's thread
 * unloads it when asked through the file CSU_MENU_RELEASE. The launcher, which stays loaded, also
 * switches the XMB's list to a new view then, as explore_plugin may still read the command it is
 * handed after the view is gone.
 */

#ifndef CSU_MENU_RELEASE_H
#define CSU_MENU_RELEASE_H

/** What the launcher does once the view is unloaded. */
enum menu_release_then
{
    /** Nothing more. */
    MENU_RELEASE_ONLY,
    /** Switches the open list to the view the user chose (list_switch.h). */
    MENU_RELEASE_SWITCH_LIST,
};

/**
 * Asks the launcher to unload the save menu's view, whose menu and pages are closed: writes
 * CSU_MENU_RELEASE. Called in paf's job by the view as it ends, and on the launcher's thread by its
 * recovery.
 * @param then what the launcher does once the view is unloaded
 */
void menu_release_request(enum menu_release_then then);

/**
 * Takes the view's request, if there is one, and deletes its file. On the launcher's thread.
 * @param then set to what is to follow the unload; MENU_RELEASE_ONLY for a text not known
 * @return 1 when the view asked to be unloaded, else 0
 */
int menu_release_take(enum menu_release_then *then);

#endif
