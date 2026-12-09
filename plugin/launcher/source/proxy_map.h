// SPDX-License-Identifier: GPL-3.0-or-later
// idle_plugin's place for the XMB's rows (proxy_map_rule.h), as the console's Cobra keeps it.

#ifndef PROXY_MAP_H
#define PROXY_MAP_H

/**
 * Brings idle_plugin's place in line for a round of the launcher's watch.
 * @param mapped whether the launcher's mapping holds; kept by the caller from round to round
 * @param webman_proxy_there whether webMAN's proxy is where webMAN installs it
 */
void proxy_map_update(int *mapped, int webman_proxy_there);

/**
 * Takes back the launcher's own mapping as it tears down.
 * @param mapped whether the launcher's mapping holds; cleared
 */
void proxy_map_release(int *mapped);

#endif
