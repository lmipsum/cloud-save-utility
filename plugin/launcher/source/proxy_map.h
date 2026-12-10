// SPDX-License-Identifier: GPL-3.0-or-later
// idle_plugin's place for the XMB's rows (proxy_map_rule.h), as the console's Cobra keeps it.

#ifndef PROXY_MAP_H
#define PROXY_MAP_H

#include "proxy_map_rule.h"

/** idle_plugin's place as the launcher keeps it from round to round. */
typedef struct
{
    /** Whether the launcher's mapping holds. */
    int mapped;
    /** Whether webMAN MOD was among the VSH plugins in the last round. */
    int webman_in_slot;
} proxy_place;

/**
 * Brings idle_plugin's place in line for a round of the launcher's watch.
 * @param place the place as the last round left it; kept by the caller from round to round
 * @param webman_proxy_there whether webMAN's proxy is where webMAN installs it
 */
void proxy_map_update(proxy_place *place, int webman_proxy_there);

/**
 * Takes back the launcher's own mapping as it tears down.
 * @param place the place as the last round left it; its mapping cleared
 */
void proxy_map_release(proxy_place *place);

#endif
