// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxy_map_rule.h"

enum proxy_map_step proxy_map_next(int webman_runs, int webman_proxy_there, int proxy_there,
                                   int *mapped)
{
    if (webman_runs && webman_proxy_there)
    {
        // webMAN maps the place to its own proxy as it starts; ours does not hold from then on. A
        // proxy of webMAN's that came while ours held the place, as with an update of webMAN's,
        // gets it at once, not only at webMAN's next refresh.
        const enum proxy_map_step step = *mapped ? PROXY_MAP_WEBMAN : PROXY_MAP_KEEP;
        *mapped = 0;
        return step;
    }
    if (!proxy_there)
    {
        // The app was deleted: a mapping to a missing module would leave idle_plugin unloadable.
        return proxy_map_teardown(mapped);
    }
    if (*mapped)
    {
        return webman_runs ? PROXY_MAP_RENEW : PROXY_MAP_KEEP;
    }
    *mapped = 1;
    return PROXY_MAP_SET;
}

int proxy_map_webman_runs(int in_slot, enum user_place place, webman_answer *last,
                          int (*answers)(void))
{
    if (!in_slot)
    {
        *last = (webman_answer){0};
        return 0;
    }
    if (place == USER_PLACE_ELSEWHERE)
    {
        last->asked = 0;
    }
    else if (place == USER_PLACE_APP_LIST && !last->asked)
    {
        last->stopped = answers() == 0;
        last->asked = 1;
    }
    return !last->stopped;
}

enum proxy_map_step proxy_map_teardown(int *mapped)
{
    if (!*mapped)
    {
        return PROXY_MAP_KEEP;
    }
    *mapped = 0;
    return PROXY_MAP_CLEAR;
}
