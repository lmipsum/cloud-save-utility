// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A batch's flow as the save menu's view starts it (batch_flow.h): its state made on the VSH's heap
 * and kept, and the XMB's list faded out behind its pages.
 */

#ifndef CSU_BATCH_FLOW_START_H
#define CSU_BATCH_FLOW_START_H

#include "batch_flow.h"
#include "save_batch.h"

/**
 * Starts a flow for a batch: makes its state, records its address in CSU_BATCH_OPEN for the
 * launcher's thread, and fades the XMB's focused list out. Runs in paf's job.
 * @param view the save menu's view
 * @param kind what the flow does with the saves
 * @param saves the batch, which the flow owns from then on; freed when the flow does not start
 * @return the flow; NULL when it could not be made or kept
 */
batch_flow *batch_flow_start(int view, enum batch_kind kind, save_batch *saves);

#endif
