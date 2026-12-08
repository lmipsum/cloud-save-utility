// SPDX-License-Identifier: GPL-3.0-or-later
// In the app's Local Storage folder, the Saved Data Utility hook (sdu_hook.h) leaves out the
// utility's first, hard-coded segment, Online Storage, through the copy of its segment interface's
// vtable, and shows the Options menu of a save without the system's Delete and Delete Multiple,
// its Copy and Copy Multiple being the app's, to the cloud (sdu_menu.h), through the copy of its
// save delegate's option interface's vtable.

#ifndef CSU_SDU_OPTIONS_HOOK_H
#define CSU_SDU_OPTIONS_HOOK_H

#include <stdint.h>

#include "sdu_hook_state.h"

/** What a walk of a list does with its objects' interface pointers. */
enum sdu_options_walk
{
    /** Hooks the segment interfaces of the Saved Data Utility's objects. */
    SDU_OPTIONS_HOOK_SEGMENTS,
    /** Hooks the option interfaces of its save delegates. */
    SDU_OPTIONS_HOOK_OPTIONS,
    /** Points both back to explore_plugin's own vtables. */
    SDU_OPTIONS_RESTORE,
};

/**
 * Where explore_plugin keeps its open option menu, as its 0x5dfd0 reads it.
 * @param delta explore_data_delta's
 * @return 0 when not as traced
 */
uint32_t sdu_options_hook_menu_open(uint32_t delta);

/**
 * Checks explore_plugin's words the hook of the Saved Data Utility's segments and options relies
 * on, finds its info panel, its focused save delegate and its USB device's title, and makes the
 * copies of its interfaces' vtables.
 * @param delta explore_data_delta's
 * @return 0 when anything is not as traced
 */
int sdu_options_hook_check(sdu_hook *hook, uint32_t delta);

/**
 * Sets or restores the interface pointers of a list's objects: only pointers that are the
 * original's are hooked, only the hook's are restored.
 * @param delta explore_data_delta's
 */
void sdu_options_hook_walk(const sdu_hook *hook, uint32_t list, uint32_t delta,
                           enum sdu_options_walk walk);

#endif
