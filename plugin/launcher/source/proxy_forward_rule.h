// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * When the launcher loads webMAN MOD's proxy as a view of its own, and when it unloads it. While
 * the app's proxy holds idle_plugin's place with webMAN out of its slot, as once webMAN unloaded
 * at its start, leaving its proxy to mount games alone, webMAN's rows reach it too; the app's
 * proxy hands those rows' actions to webMAN's through this view (plugin/proxy), so the view is
 * kept loaded as long as that lasts (proxy_map_forwards).
 */

#ifndef PROXY_FORWARD_RULE_H
#define PROXY_FORWARD_RULE_H

/** What the launcher asks paf for with the view. */
enum proxy_forward_step
{
    /** Nothing. */
    PROXY_FORWARD_KEEP,
    /** To load it. */
    PROXY_FORWARD_LOAD,
    /** To unload it. */
    PROXY_FORWARD_UNLOAD,
};

/** Where the view is, as the launcher's asks left it; kept by the launcher from round to round. */
enum proxy_forward_state
{
    /** Neither loaded nor asked for. */
    PROXY_FORWARD_NONE,
    /** Its load was asked for. */
    PROXY_FORWARD_LOADING,
    /** Its load ended without the view: not asked for again until the view is wanted anew. */
    PROXY_FORWARD_FAILED,
    /** Loaded. */
    PROXY_FORWARD_UP,
    /** Its unload was asked for. */
    PROXY_FORWARD_UNLOADING,
};

/** What the launcher sees of the view in a round. */
typedef struct
{
    /** Whether the view is to be loaded (proxy_map_forwards). */
    int wanted;
    /** Whether the view is loaded. */
    int loaded;
    /** Whether paf's handler of a load asked for has not run yet. */
    int loading;
} proxy_forward_seen;

/**
 * The step for a round of the launcher's watch.
 * @param seen what the launcher sees of the view
 * @param state where the view is; updated to what it is after the step
 */
enum proxy_forward_step proxy_forward_next(const proxy_forward_seen *seen,
                                           enum proxy_forward_state *state);

/**
 * The step as the launcher tears down, once no load is under way: the view is unloaded, once.
 * @param loaded whether the view is loaded
 * @param state where the view is; updated to what it is after the step
 */
enum proxy_forward_step proxy_forward_teardown(int loaded, enum proxy_forward_state *state);

#endif
