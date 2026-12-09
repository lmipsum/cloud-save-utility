// SPDX-License-Identifier: GPL-3.0-or-later
// When the launcher puts the app's proxy in idle_plugin's place, and when it takes it back. The
// XMB's rows run through idle_plugin; webMAN MOD maps it to its own proxy as it starts or
// refreshes and as the user comes back from a game, so while webMAN runs with its proxy the place
// is its own. Without webMAN, or after webMAN unloaded itself as it can on start, nothing would run
// the app's rows, so the app's proxy takes the place, as long as the app is there to bring it; it
// hands webMAN's rows on to webMAN's proxy (proxy_forward_rule.h).

#ifndef PROXY_MAP_RULE_H
#define PROXY_MAP_RULE_H

/** What the launcher does with idle_plugin's place. */
enum proxy_map_step
{
    /** Leaves it as it is. */
    PROXY_MAP_KEEP,
    /** Maps it to the app's proxy. */
    PROXY_MAP_SET,
    /** Maps it to the app's proxy again: webMAN without its proxy maps the place to nothing as it
     * refreshes. */
    PROXY_MAP_RENEW,
    /** Takes the mapping back, so idle_plugin is the system's again. */
    PROXY_MAP_CLEAR,
    /** Maps it to webMAN's proxy, as webMAN would at its next refresh. */
    PROXY_MAP_WEBMAN,
};

/**
 * The step for a round of the launcher's watch.
 * @param webman_runs whether webMAN MOD is among the running VSH plugins
 * @param webman_proxy_there whether webMAN's proxy is where webMAN installs it
 * @param proxy_there whether the app's proxy is where the app installs it
 * @param mapped whether the launcher's mapping holds; updated to what it is after the step
 */
enum proxy_map_step proxy_map_next(int webman_runs, int webman_proxy_there, int proxy_there,
                                   int *mapped);

/**
 * The step as the launcher tears down: only a mapping of its own is taken back, never webMAN's.
 * @param mapped whether the launcher's mapping holds; cleared
 */
enum proxy_map_step proxy_map_teardown(int *mapped);

#endif
