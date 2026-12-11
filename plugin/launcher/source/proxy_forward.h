// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * webMAN MOD's proxy as a view of the launcher's, for the rows of webMAN's the app's proxy hands on
 * (proxy_forward_rule.h); loaded as the XMB loads idle_plugin.
 */

#ifndef PROXY_FORWARD_H
#define PROXY_FORWARD_H

#include "launcher_state.h"
#include "proxy_forward_rule.h"

/**
 * Brings the view in line for a round of the launcher's watch, on the launcher's thread; paf's
 * handlers are counted in the launcher's state.
 * @param state the launcher's state
 * @param wanted whether the view is to be loaded (proxy_map_forwards)
 * @param forward where the view is; kept by the caller from round to round
 */
void proxy_forward_update(launcher_state *state, int wanted, enum proxy_forward_state *forward);

/**
 * From the launcher's teardown, once no load is under way: unloads the view when it is loaded.
 * @param state the launcher's state
 * @param forward where the view is; kept by the caller from round to round
 */
void proxy_forward_release(launcher_state *state, enum proxy_forward_state *forward);

#endif
