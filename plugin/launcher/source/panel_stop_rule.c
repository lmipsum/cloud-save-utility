// SPDX-License-Identifier: GPL-3.0-or-later
#include "panel_stop_rule.h"

enum panel_stop panel_stop_rule(int same_page, int timer_armed, int stopped)
{
    if (!same_page)
    {
        // The timer went with the page it was on.
        return PANEL_STOP_DONE;
    }
    if (stopped)
    {
        // A timer armed again as the last call ran stops at its next call.
        return timer_armed ? PANEL_STOP_WAIT : PANEL_STOP_DONE;
    }
    // A page made anew where the old one was has no timer, nor has one whose last call is midway.
    return timer_armed ? PANEL_STOP_WAIT : PANEL_STOP_ARM_AGAIN;
}
