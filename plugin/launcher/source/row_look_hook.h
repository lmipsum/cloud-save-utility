// SPDX-License-Identifier: GPL-3.0-or-later
// In the app's own lists, the hook (sdu_hook.h) lays the cloud's save rows that show an ICON0 out
// as the Saved Data Utility lays its save rows out: the wide icon, grown as the utility's by the
// Options menu. explore_plugin lays such a row out anew whenever it builds the row's PhXmItem, as
// on a scroll, and whenever its icon's texture arrives, from its own timer in paf's job; the hook's
// copies of the row's build and arrival lay it out as the utility's right after, in the same call.
// A row whose texture arrived before the hook reached it, within the hook's tick, is laid out by
// the hook at once. The folders of the games in the list the Cloud Storage row opens get the look
// of the utility's folder of a game's saves alike: the wide folder frame, with a save's icon in it.

#ifndef CSU_ROW_LOOK_HOOK_H
#define CSU_ROW_LOOK_HOOK_H

#include <stdint.h>

#include "sdu_hook_state.h"

/**
 * Checks explore_plugin's words the hook of the app's rows relies on: the module item's class, its
 * arrival and builder, and the Saved Data Utility's look; makes the copy of the class's vtable.
 * @param delta explore_data_delta's
 * @return 0 when anything is not as traced
 */
int row_look_hook_check_rows(sdu_hook *hook, uint32_t delta);

/**
 * Checks explore_plugin's words the hook of the app's game folders relies on: the folder item's
 * class, its arrival and builder, and the Saved Data Utility's folder look; makes the copy of the
 * class's vtable.
 * @param delta explore_data_delta's
 * @return 0 when anything is not as traced
 */
int row_look_hook_check_folders(sdu_hook *hook, uint32_t delta);

/** Hooks the new save rows and game folders of the current level's lists, where they are the app's.
 */
void row_look_hook_round(const sdu_hook *hook);

/** Points the hooked rows and folders of a list back to explore_plugin's own vtables. */
void row_look_hook_restore(const sdu_hook *hook, uint32_t list);

#endif
