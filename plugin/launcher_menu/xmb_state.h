// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What the XMB had the input on before the save menu took it, and giving the input back there.
 * The launcher saves it as the menu opens; the save menu's view gives it back as the menu or its
 * last page closes, or recovery does. The state is kept in a file (CSU_XMB_STATE): the launcher
 * and the save menu's view are two modules, and neither keeps writable globals.
 */

#ifndef CSU_XMB_STATE_H
#define CSU_XMB_STATE_H

/**
 * @name Whether the focused list hides its other rows' labels
 * The app's save lists and the system's hide them; the other lists show them, and there the labels
 * come back with the input.
 * @{
 */
#define XMB_STATE_LABELS_SHOWN 0
#define XMB_STATE_LABELS_HIDDEN 1
/** @} */

/**
 * Saves explore_plugin's view, its active page node and its focused list to CSU_XMB_STATE, and
 * fades out the focused list's other rows' labels. Without explore_plugin, or when the write
 * fails, the file is deleted instead. In paf's job, before the save menu's view takes the input.
 * @param other_labels_hidden XMB_STATE_LABELS_SHOWN or XMB_STATE_LABELS_HIDDEN
 */
void xmb_state_save(int other_labels_hidden);

/**
 * Gives the input back to the XMB's list: makes explore_plugin the active view, activates the page
 * node saved (else its list page by name), and focuses the list saved while that is still one of
 * explore_plugin's lists (else the level the user is on), whose other rows' labels fade in again
 * where the list showed them. explore_plugin's menu look goes first (explore_menu_look.h).
 * xmb_plugin's page is the fallback. The saved state is used up: CSU_XMB_STATE is deleted. In
 * paf's job as the menu closes, or on the launcher's thread in recovery.
 */
void xmb_state_restore(void);

#endif
