// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxy_forward_rule.h"

/** Takes in what became of the last ask: the view loaded, gone, or its load ended without it. */
static void settle(const proxy_forward_seen *seen, enum proxy_forward_state *state)
{
    if (*state == PROXY_FORWARD_UNLOADING)
    {
        if (!seen->loaded)
        {
            *state = PROXY_FORWARD_NONE;
        }
    }
    else if (seen->loaded)
    {
        *state = PROXY_FORWARD_UP;
    }
    else if (*state == PROXY_FORWARD_LOADING && !seen->loading)
    {
        *state = PROXY_FORWARD_FAILED;
    }
    else if (*state == PROXY_FORWARD_UP)
    {
        // Gone without the launcher's ask.
        *state = PROXY_FORWARD_NONE;
    }
}

enum proxy_forward_step proxy_forward_next(const proxy_forward_seen *seen,
                                           enum proxy_forward_state *state)
{
    settle(seen, state);
    if (*state == PROXY_FORWARD_UP && !seen->wanted)
    {
        *state = PROXY_FORWARD_UNLOADING;
        return PROXY_FORWARD_UNLOAD;
    }
    if (*state == PROXY_FORWARD_FAILED && !seen->wanted)
    {
        *state = PROXY_FORWARD_NONE;
    }
    // A second load under the same name would leave a view that no unload reaches.
    if (*state == PROXY_FORWARD_NONE && seen->wanted && !seen->loading)
    {
        *state = PROXY_FORWARD_LOADING;
        return PROXY_FORWARD_LOAD;
    }
    return PROXY_FORWARD_KEEP;
}

enum proxy_forward_step proxy_forward_teardown(int loaded, enum proxy_forward_state *state)
{
    const proxy_forward_seen seen = {0, loaded, 0};
    return proxy_forward_next(&seen, state);
}
