// SPDX-License-Identifier: GPL-3.0-or-later
// Once the save menu's view is gone, the save the Saved Data Utility's cursor is on gets the
// focus-in explore_plugin gives it when the cursor comes to its row, should the menu's dialogs have
// taken the focus from the list: its texts, info panel and PIC1 back (sdu_hook.h).

#ifndef CSU_SDU_REFOCUS_H
#define CSU_SDU_REFOCUS_H

#include <stdint.h>

#include "sdu_hook_state.h"

/**
 * Whether the save's focus-in is as traced: the delegate interface's slot, its code, the globals it
 * sets, and the builder's keeping of the PhXmItem.
 * @param hook its info panel and focused delegate found already (sdu_options_hook_check)
 * @param delta explore_data_delta's
 */
int sdu_refocus_as_traced(const sdu_hook *hook, uint32_t delta);

/**
 * A round of the hook's timer: once the save menu's view is gone after sdu_hook_refocus, gives
 * the save the cursor is on its focus-in again, unless a save has it.
 * @param delta explore_data_delta's
 */
void sdu_refocus_round(sdu_hook *hook, uint32_t delta);

#endif
