// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The XMB's category, as explore_plugin keeps which one has the input.
 */

#ifndef CSU_XMB_CATEGORY_H
#define CSU_XMB_CATEGORY_H

/**
 * Gives explore_plugin's focus back to the category the XMB's bar shows, with the same call
 * xmb_plugin focuses a category with. explore_plugin's list dialog moves that focus to a category
 * of its own, which keeps it after the dialog closes; without this call the XMB's lists would not
 * take the input. Logs and does nothing when the bar or the call is not found.
 */
void xmb_category_refocus(void);

#endif
