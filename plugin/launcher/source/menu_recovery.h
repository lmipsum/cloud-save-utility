// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A way back to the XMB should the save menu ever keep the input: the recovery request
 * (CSU_MENU_REFOCUS) has the launcher close whatever the menu has open.
 */

#ifndef CSU_MENU_RECOVERY_H
#define CSU_MENU_RECOVERY_H

/**
 * Takes away the question's dialog if one is open, closes the menu with its submenus and the
 * view's pages, puts the XMB's looks back, gives the XMB the input, and has the view unloaded on
 * the launcher's next round. Deletes CSU_DIALOG_OPEN and CSU_MENU_TARGET. On the launcher's thread,
 * not in paf's job (menu_recovery.c).
 */
void menu_recover(void);

#endif
