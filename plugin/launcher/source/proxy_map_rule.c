// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxy_map_rule.h"

enum proxy_map_step proxy_map_next(int webman_in_slot, enum user_place place,
                                   int webman_proxy_there, int proxy_there, int *mapped)
{
    const int webman_there = webman_in_slot && webman_proxy_there;
    if (!proxy_there)
    {
        // The app was deleted: a mapping to a missing module would leave idle_plugin unloadable.
        return proxy_map_teardown(webman_there, mapped);
    }
    if (webman_in_slot && place == USER_PLACE_UNKNOWN)
    {
        // No row of the XMB's runs meanwhile, and webMAN may be mapping the place itself.
        return PROXY_MAP_KEEP;
    }
    if (webman_there && place != USER_PLACE_APP_LIST)
    {
        // webMAN maps the place to its own proxy as it starts; ours does not hold from then on. A
        // proxy of webMAN's that came while ours held the place, as with an update of webMAN's,
        // gets it at once, not only at webMAN's next refresh.
        const enum proxy_map_step step = *mapped ? PROXY_MAP_WEBMAN : PROXY_MAP_KEEP;
        *mapped = 0;
        return step;
    }
    if (*mapped)
    {
        // A webMAN in its slot may take the place back at any refresh, with no round told.
        return webman_in_slot ? PROXY_MAP_RENEW : PROXY_MAP_KEEP;
    }
    *mapped = 1;
    return PROXY_MAP_SET;
}

int proxy_map_forwards(int mapped, int webman_in_slot, int webman_proxy_there)
{
    return mapped && !webman_in_slot && webman_proxy_there;
}

enum proxy_map_step proxy_map_teardown(int webman_there, int *mapped)
{
    if (!*mapped)
    {
        return PROXY_MAP_KEEP;
    }
    *mapped = 0;
    // The system's module would run none of webMAN's rows until webMAN's next refresh.
    return webman_there ? PROXY_MAP_WEBMAN : PROXY_MAP_CLEAR;
}
