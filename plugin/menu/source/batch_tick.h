// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A flow's tick: a paf timer on the list page that keeps the flow's pages up to date in paf's
 * job, where their widgets are made and closed, as ps3_savedata_plugin (4.82/4.88) keeps its pages
 * with timers of their own (its conflict column's: ELF 0x120f4). Each tick runs the flow's
 * questions (batch_question.h), then keeps the selection page and the conflict page.
 */

#ifndef CSU_BATCH_TICK_H
#define CSU_BATCH_TICK_H

#include "batch_flow.h"

/**
 * Starts the flow's tick, which batch_flow_take_down stops. Runs in paf's job; the list page
 * (CSU_LIST_PAGE) must be open, else no tick starts.
 * @param flow the flow the tick keeps; each tick checks it has not ended
 */
void batch_tick_start(batch_flow *flow);

#endif
