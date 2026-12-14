// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_tick.h"

#include <stddef.h>

#include "batch_question.h"
#include "conflict_tick.h"
#include "csu_log.h"
#include "paf.h"
#include "csu_plugin_paths.h"
#include "select_tick.h"

/** The tick's interval: often enough that a row's box comes with the row as the list scrolls. */
#define TICK_MILLISECONDS 100.0f

/** One tick of the flow, in paf's job. */
static void on_tick(void *page, void *untraced, void *untraced_too, void *data)
{
    (void)page;
    (void)untraced;
    (void)untraced_too;
    batch_flow *flow = batch_flow_live(data);
    if (flow == NULL || !batch_question_tick(flow))
    {
        return;
    }
    select_tick(flow);
    conflict_tick(flow);
}

void batch_tick_start(batch_flow *flow)
{
    void *page = View_FindWidget(flow->view, CSU_LIST_PAGE);
    if (page == NULL)
    {
        csu_log("no list page for the tick");
        return;
    }
    PhHandler_SetIntervalCB(page, BATCH_TICK_TIMER, on_tick, flow, TICK_MILLISECONDS);
}
