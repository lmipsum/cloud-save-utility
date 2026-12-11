// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxy_forward.h"

#include <stddef.h>

#include "csu_log.h"
#include "paf.h"
#include "view_load.h"
#include "vsh_plugins.h"
#include "webman_proxy.h"

/** The resources the XMB loads idle_plugin with; webMAN's proxy uses none of its own. */
#define IDLE_PLUGIN_RCO "/dev_flash/vsh/resource/idle_plugin.rco"

/**
 * paf's handler once the view is up, or not, in paf's job: a failed load is not asked for again.
 * @param view the loaded view; NULL when the load failed
 */
static void on_loaded(void *view)
{
    if (view == NULL)
    {
        csu_log("proxy: webMAN's proxy did not load");
    }
    launcher_state *state = launcher_state_find();
    if (state != NULL)
    {
        launcher_state_set_forward_loading(state, 0);
    }
    launcher_state_handler_ran(state);
}

/**
 * paf's handler once the view is gone, in paf's job.
 * @param name the view's name; unused
 */
static void on_unloaded(const char *name)
{
    (void)name;
    launcher_state_handler_ran(launcher_state_find());
}

/** Has paf load the view. */
static void load(launcher_state *state)
{
    if (!launcher_state_hand_handler(state))
    {
        return;
    }
    const view_request request = {WEBMAN_PROXY_VIEW, IDLE_PLUGIN_RCO, WEBMAN_PROXY_SPRX,
                                  VIEW_DRAW_PRIORITY_DEFAULT};
    launcher_state_set_forward_loading(state, 1);
    if (!view_load(&request, (void *)on_loaded))
    {
        launcher_state_set_forward_loading(state, 0);
        launcher_state_handler_ran(state);
    }
}

/** Has paf unload the view; the handler is counted however far the teardown is. */
static void unload(launcher_state *state)
{
    launcher_state_count_handler(state);
    View_UnloadAsync(WEBMAN_PROXY_VIEW, (void *)on_unloaded, 1);
}

/** Does a step of proxy_forward_rule.h. */
static void take_step(launcher_state *state, enum proxy_forward_step step)
{
    if (step == PROXY_FORWARD_LOAD)
    {
        load(state);
    }
    else if (step == PROXY_FORWARD_UNLOAD)
    {
        unload(state);
    }
}

void proxy_forward_update(launcher_state *state, int wanted, enum proxy_forward_state *forward)
{
    const int loaded = View_Find(WEBMAN_PROXY_VIEW) != 0;
    // While a game runs, the XMB has less of the VSH's memory, and no row of webMAN's to run.
    if (!loaded && View_Find(VSH_GAME_PLUGIN) != 0)
    {
        return;
    }
    const proxy_forward_seen seen = {wanted, loaded, launcher_state_forward_loading(state)};
    take_step(state, proxy_forward_next(&seen, forward));
}

void proxy_forward_release(launcher_state *state, enum proxy_forward_state *forward)
{
    take_step(state, proxy_forward_teardown(View_Find(WEBMAN_PROXY_VIEW) != 0, forward));
}
