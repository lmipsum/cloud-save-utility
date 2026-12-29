// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The save menu's plugin view (plugin/menu): loaded with its RCO as xmb_plugin loads its plugins,
 * so that its pages can open as the option menu and full screen; unloaded again once they closed.
 */

#ifndef CSU_MENU_VIEW_H
#define CSU_MENU_VIEW_H

#include "launcher_state.h"

/** Whether the save menu's view is loaded. */
int menu_view_loaded(void);

/**
 * Whether one of the save menu's full-screen pages is open over the XMB: its information, delete,
 * list, frame, conflict or dialog page; its options menu alone is none. In paf's job, where the
 * pages live.
 */
int menu_view_page_open(void);

/**
 * Has paf load the save menu's view, which then opens its menu for the target the launcher left;
 * from the launcher's thread or paf's job. paf's handler is counted in the launcher's state.
 * @return 1 when the load was asked for; 0 when not, as its files are missing or the launcher
 *         tears down
 */
int menu_view_load(launcher_state *state);

/** Whether paf was asked to unload the save menu's view, and its handler has not run yet. */
int menu_view_unloading(const launcher_state *state);

/**
 * From the launcher's thread: has paf unload the save menu's view, when it is loaded and not
 * being unloaded already; paf's handler is counted in the launcher's state.
 */
void menu_view_unload(launcher_state *state);

/**
 * From the launcher's thread: unloads the save menu's view when it asked for it, once its menu
 * and pages closed, then switches the XMB's list to the chosen view when it asked for that too.
 * The switch blocks for up to about 6 s (list_switch_to_kept_view()); it is skipped while the
 * launcher tears down.
 * @return 1 when the view had asked, else 0
 */
int menu_view_take_release(launcher_state *state);

#endif
