// SPDX-License-Identifier: GPL-3.0-or-later
// The module the launcher maps idle_plugin to on the app's lists, and elsewhere when webMAN MOD is
// not there with its proxy (proxy_map_rule.h), so that the XMB's rows start the app without it.
// The XMB loads idle_plugin for a row whose module_name names it and hands it the row's
// module_action; webMAN's own proxy does the same and passes the action to webMAN, which runs the
// row's script. This one runs the app's scripts itself (xmb_script.h), and the launcher does the
// rest, as it does for webMAN's.
// Any other action is a row of webMAN's: it goes on to webMAN's proxy, which the launcher keeps
// loaded meanwhile once webMAN left its slot (proxy_forward_rule.h); beside webMAN in its slot,
// the place is webMAN's own wherever its rows are.
//
// It registers itself the way webMAN's proxy and the system's plugins do: module_start hands paf
// the module's interface 1, {init, start, stop, exit}; init hands the view its ACT0 interface,
// whose first entry the XMB calls with the action.
//
// The module's only segment is read-only once loaded, so nothing here writes to a global.

#include <stddef.h>
#include <sys/prx.h>
#include <sys/prx_module.h>

#include "csu_file.h"
#include "csu_log.h"
#include "paf.h"
#include "vsh_plugins.h"
#include "webman_proxy.h"
#include "xmb_script.h"

// A script of the app's is a few short lines.
#define SCRIPT_ROOM 1024

static void act(const char *action);

/** Hands a row's action on to webMAN's proxy, as the XMB would have called it. */
static void hand_on(const char *action)
{
    const int view = View_Find(WEBMAN_PROXY_VIEW);
    const void *const *entries =
        view != 0 ? (const void *const *)plugin_GetInterface(view, VSH_ACTION_INTERFACE) : NULL;
    const vsh_action_run run = entries != NULL ? (vsh_action_run)entries[0] : NULL;
    if (run == NULL)
    {
        csu_log("proxy: no proxy of webMAN's for the action");
        return;
    }
    // A copy of this module in webMAN's place would hand the action to itself without an end.
    if (run == act)
    {
        csu_log("proxy: webMAN's proxy is this one");
        return;
    }
    run(action);
}

/** ACT0, entry 0: the XMB calls it with the row's module_action. */
static void act(const char *action)
{
    const char *path = xmb_script_path(action);
    if (path == NULL)
    {
        hand_on(action);
        return;
    }
    char script[SCRIPT_ROOM];
    const int64_t read = csu_read_file(path, script, sizeof script);
    // A script cut short could leave half an action, which the app would take as a whole one.
    if (read < 0 || read >= (int64_t)sizeof script - 1)
    {
        csu_log("proxy: the row's script cannot be read whole");
        return;
    }
    // Made here: a table of another file's functions would go to .data.rel.ro, which the module's
    // read-only segment refuses (plugin/tools/read_only_segment.py).
    const struct xmb_script_files files = {csu_remove_file, csu_append_line};
    csu_log(xmb_script_run(script, &files) ? "proxy: script run" : "proxy: script refused");
}

static const void *const kActionInterface[] = {
    (const void *)act,
    NULL,
    NULL,
};

/** Interface 1, entry 0: paf calls it with the new view once the module is started. */
static void view_init(int view)
{
    View_SetInterface(view, VSH_ACTION_INTERFACE, kActionInterface);
}

/** Interface 1, entry 1. */
static int view_start(void)
{
    return 0;
}

/** Interface 1, entry 2. */
static int view_stop(void)
{
    return 0;
}

/** Interface 1, entry 3. */
static void view_exit(void) {}

// What paf::Module::SetInterface(module, 1, ...) gets from the system's plugins.
static const void *const kInterface[] = {
    (const void *)view_init,
    (const void *)view_start,
    (const void *)view_stop,
    (const void *)view_exit,
};

int module_start(size_t args, void *argp)
{
    // paf's Module::Start passes 4 bytes: the paf::Module.
    const int module = (args >= 4 && argp != NULL) ? *(const int *)argp : 0;
    if (module != 0)
    {
        Module_SetInterface(module, 1, kInterface);
    }
    return SYS_PRX_RESIDENT;
}

int module_stop(size_t args, void *argp)
{
    (void)args;
    (void)argp;
    return SYS_PRX_STOP_OK;
}
