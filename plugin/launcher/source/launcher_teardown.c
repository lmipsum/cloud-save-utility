// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher_teardown.h"

void launcher_teardown_start(launcher_teardown *teardown, uint64_t now)
{
    const launcher_teardown first = {TEARDOWN_MENU_SETTLE, now, 0};
    *teardown = first;
}

/** Whether what a step waits for is there. */
static int step_over(enum teardown_step step, const teardown_seen *seen)
{
    switch (step)
    {
    case TEARDOWN_MENU_SETTLE:
    case TEARDOWN_HANDLERS:
        return seen->pending_handlers == 0;
    case TEARDOWN_MENU_GONE:
        return !seen->menu_loaded && seen->pending_handlers == 0;
    case TEARDOWN_HOOK:
        return seen->hook_released;
    case TEARDOWN_TIMERS:
        return seen->timers_gone;
    case TEARDOWN_DONE:
        return 0;
    default:
        // The steps of work alone are over once done.
        return 1;
    }
}

enum teardown_step launcher_teardown_step(launcher_teardown *teardown, const teardown_seen *seen,
                                          uint64_t now, int *slow)
{
    *slow = 0;
    if (step_over(teardown->step, seen))
    {
        teardown->step = (enum teardown_step)(teardown->step + 1);
        teardown->since = now;
        teardown->reported = 0;
    }
    else if (teardown->step != TEARDOWN_DONE && !teardown->reported &&
             now - teardown->since > TEARDOWN_REPORT_MICROSECONDS)
    {
        teardown->reported = 1;
        *slow = 1;
    }
    return teardown->step;
}
