// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The app's Local Storage folder is the system's own Saved Data Utility (the app's XmbLists): a
 * <Query class="type:x-xmb/xmlsavedata-ps3"> under the app's folder row. In that instance alone,
 * and never in the system's own Saved Data Utility, the hook:
 * - leaves out the utility's first, hard-coded segment, Online Storage;
 * - shows the Options menu of a save without the system's Delete and Delete Multiple, its Copy
 *   and Copy Multiple being the app's, to the cloud (sdu_menu.h), which the save menu's view runs
 *   (local_menu.h).
 * In the app's own lists, the hook gives the cloud's save rows and game folders the Saved Data
 * Utility's look (xmb_row_look_hook.h).
 * Once the save menu's view is gone, the save the cursor is on gets the focus-in explore_plugin
 * gives it when the cursor comes to its row, should the menu have taken the focus from the list.
 * It does so object by object: the objects get a copy of their (interface's) vtable, on the VSH's
 * heap, with some slots the hook's; explore_plugin's code, its globals and the flash are never
 * written. Every word the hook relies on is checked against the traced firmware (4.82/4.88)
 * first, else that part is not hooked. It all runs on a repeating timer in paf's job, where
 * explore_plugin runs too, and never while one of explore_plugin's option menus is open. Once
 * taken away, as the launcher tears down, the hook stays away until the VSH starts anew.
 */

#ifndef CSU_SDU_HOOK_H
#define CSU_SDU_HOOK_H

#include "launcher_state.h"

/** The hook's state, on the VSH's heap: the hooked objects' vtables are in it. */
typedef struct sdu_hook sdu_hook;

/**
 * The hook's state for this start of the VSH, made once by the launcher's thread and never freed,
 * as hooked objects may point into it until they are gone.
 * @param launcher the launcher's state, for the save menu the hook's Copy opens
 * @return NULL when the heap had no room, and nothing is hooked then
 */
sdu_hook *sdu_hook_make(launcher_state *launcher);

/**
 * From the launcher's thread: arms the hook's timer on xmb_plugin's page, anew when the page is a
 * new one, as xmb_row_panel_round does; has the hook taken away once asked to.
 * @param hook the hook; NULL when none was made
 * @param releasing whether the launcher tears down: the hook is taken away, for good
 * @return 1 once releasing and nothing of the hook runs any more: it is taken away from every
 * object and its timer stopped, none was made, or neither its page nor explore_plugin is there
 */
int sdu_hook_round(sdu_hook *hook, int releasing);

/**
 * From the launcher's thread: while another game is in front, the hook's timer stops itself at its
 * next call, in paf's job, where it may be stopped without a race; sdu_hook_round arms it again
 * once the game ended.
 * @param hook the hook; NULL when none was made, and nothing happens
 * @param in_front whether another game is in front
 */
void sdu_hook_game_in_front(sdu_hook *hook, int in_front);

/**
 * From the launcher's thread, as the save menu's view is released: once it is gone, the save the
 * Saved Data Utility's cursor is on gets its focus-in again, its texts, info panel and PIC1, if the
 * menu's dialogs took the focus from the list (sdu_refocus.h).
 * @param hook the hook; NULL when none was made, and nothing happens
 */
void sdu_hook_refocus(sdu_hook *hook);

#endif
