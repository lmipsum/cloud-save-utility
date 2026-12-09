// SPDX-License-Identifier: GPL-3.0-or-later
// What the XMB had the input on before the save menu took it, and giving it back so. The launcher
// saves it as the menu opens; the save menu's view, or recovery, gives it back as the menu or its
// last page closes. It is kept in a file, as the modules write no globals and are two.

#ifndef CSU_XMB_STATE_H
#define CSU_XMB_STATE_H

// Whether the focused list hides its other rows' labels: the app's save lists and the system's
// do; the other lists show them, and they come back with the input.
#define XMB_STATE_LABELS_SHOWN 0
#define XMB_STATE_LABELS_HIDDEN 1

/**
 * Saves explore_plugin's view, its active page node and its focused list, whose other rows' labels
 * fade out.
 * @param other_labels_hidden XMB_STATE_LABELS_SHOWN or XMB_STATE_LABELS_HIDDEN
 */
void xmb_state_save(int other_labels_hidden);

/**
 * Gives the input back to the XMB's list: makes explore_plugin the active view, activates the page
 * node saved (else its list page by name), and focuses the list saved while that is still one of
 * explore_plugin's lists (else the level the user is on), whose other rows' labels fade in again
 * where the list showed them. explore_plugin's menu look goes first (explore_menu_look.h).
 * xmb_plugin's page is the fallback. The saved state is used up.
 */
void xmb_state_restore(void);

#endif
