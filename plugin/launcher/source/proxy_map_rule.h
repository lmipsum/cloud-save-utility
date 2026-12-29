// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * When the launcher puts the app's proxy in idle_plugin's place, and when it takes it back. The
 * XMB's rows run through idle_plugin; webMAN MOD maps it to its own proxy as it starts or
 * refreshes and as the user comes back from a game. While the user is on the app's lists the place
 * is the app's, so that their rows run whether webMAN runs or stopped itself; elsewhere it is
 * webMAN's while webMAN is in its slot with its proxy. While the XMB's lists cannot be read, as a
 * game runs, nothing changes beside webMAN. Without webMAN the app's proxy holds the place
 * everywhere, as long as the app is there to bring it; it hands webMAN's rows on to webMAN's proxy
 * (proxy_forward_rule.h).
 */

#ifndef PROXY_MAP_RULE_H
#define PROXY_MAP_RULE_H

/** Where the user is in the XMB, as the launcher can tell. */
enum xmb_place
{
    /** Not known: explore_plugin's query was not readable. */
    XMB_PLACE_UNKNOWN,
    /** Elsewhere than on the app's lists. */
    XMB_PLACE_ELSEWHERE,
    /** On one of the app's lists. */
    XMB_PLACE_APP_LIST,
};

/** What the launcher does with idle_plugin's place. */
enum proxy_map_step
{
    /** Leaves it as it is. */
    PROXY_MAP_KEEP,
    /** Maps it to the app's proxy. */
    PROXY_MAP_SET,
    /** Maps it to the app's proxy again: webMAN maps the place to its own proxy, or without it to
     * nothing, as it refreshes. */
    PROXY_MAP_RENEW,
    /** Takes the mapping back, so idle_plugin is the system's again. */
    PROXY_MAP_CLEAR,
    /** Maps it to webMAN's proxy, as webMAN would at its next refresh. */
    PROXY_MAP_WEBMAN,
};

/**
 * The step for a round of the launcher's watch.
 * @param webman_in_slot whether webMAN MOD is among the VSH plugins, running or stopped
 * @param place where the user is
 * @param webman_proxy_there whether webMAN's proxy is where webMAN installs it
 * @param proxy_there whether the app's proxy is where the app installs it
 * @param mapped whether the launcher's mapping holds; updated to what it is after the step
 */
enum proxy_map_step proxy_map_next(int webman_in_slot, enum xmb_place place, int webman_proxy_there,
                                   int proxy_there, int *mapped);

/**
 * Whether webMAN's proxy is to be loaded beside the app's (proxy_forward_rule.h): only while the
 * app's proxy holds the place with webMAN out of its slot, as when webMAN unloads at its start and
 * leaves its proxy mounting games alone.
 * @param mapped whether the launcher's mapping holds
 * @param webman_in_slot whether webMAN MOD is among the VSH plugins, running or stopped
 * @param webman_proxy_there whether webMAN's proxy is where webMAN installs it
 */
int proxy_map_forwards(int mapped, int webman_in_slot, int webman_proxy_there);

/**
 * The step as the launcher tears down: only a mapping of its own is taken back, never webMAN's,
 * and the place goes to webMAN's proxy when webMAN is there with it.
 * @param webman_there whether webMAN MOD is among the VSH plugins with its proxy where webMAN
 *        installs it
 * @param mapped whether the launcher's mapping holds; cleared
 */
enum proxy_map_step proxy_map_teardown(int webman_there, int *mapped);

#endif
