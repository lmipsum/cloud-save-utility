// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What the conflict page (conflict_page.h) needs done on the flow's tick (batch_tick.h): its
 * button column is placed by its labels' widths, which paf measures only after the page shows.
 */

#ifndef CSU_CONFLICT_TICK_H
#define CSU_CONFLICT_TICK_H

#include "batch_flow.h"

/**
 * Places the conflict page's button column once its labels are measured; does nothing while the
 * flow shows no conflict page. Runs in paf's job, on the flow's tick.
 */
void conflict_tick(batch_flow *flow);

#endif
