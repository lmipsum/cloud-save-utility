// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The module the launcher maps idle_plugin to on the app's lists, and elsewhere when webMAN MOD is
 * not there with its proxy (proxy_map_rule.h), so that the XMB's rows start the app without it.
 * The XMB loads idle_plugin for a row whose module_name names it and hands it the row's
 * module_action; webMAN's own proxy does the same and passes the action to webMAN, which runs the
 * row's script. This one runs the app's scripts itself (xmb_script.h), and the launcher does the
 * rest, as it does for webMAN's.
 * Any other action is a row of webMAN's: it goes on to webMAN's proxy, which the launcher keeps
 * loaded meanwhile once webMAN left its slot (proxy_forward_rule.h). While webMAN is in its slot,
 * idle_plugin's place stays webMAN's own proxy wherever webMAN's rows are.
 *
 * module_start registers the module's interface 1 with paf (paf.h, Module_SetInterface); its init
 * sets the view's ACT0 interface, whose first entry the XMB calls with the action.
 *
 * The module's only segment is read-only once loaded, so nothing here writes to a global.
 */

#include <stddef.h>
#include <sys/prx.h>
#include <sys/prx_module.h>

#include "csu_file.h"
#include "csu_log.h"
#include "paf.h"
#include "vsh_plugins.h"
#include "webman_proxy.h"
#include "xmb_script.h"

/** A script buffer's bytes: a script of the app's is a few short lines. */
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

/**
 * ACT0's entry 0, which the XMB calls with a row's module_action: runs the app's script the action
 * names, and hands any other action on to webMAN's proxy.
 */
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

/** The view's ACT0 interface (VSH_ACTION_INTERFACE). */
static const void *const kActionInterface[] = {
    (const void *)act,
    NULL,
    NULL,
};

/** Interface 1's init: paf calls it with the new view once the module is started. */
static void view_init(int view)
{
    View_SetInterface(view, VSH_ACTION_INTERFACE, kActionInterface);
}

static int view_start(void)
{
    return 0;
}

static int view_stop(void)
{
    return 0;
}

static void view_exit(void) {}

/** The module's interface 1, as paf.h's Module_SetInterface describes it. */
static const void *const kInterface[] = {
    (const void *)view_init,
    (const void *)view_start,
    (const void *)view_stop,
    (const void *)view_exit,
};

/**
 * Starts the module: registers its interface 1 with paf, which then calls view_init.
 *
 * paf calls it through Module::Start as it loads the module for idle_plugin's view, in the job it
 * loads views in (View_LoadAsync).
 * @param args the bytes at argp: 4, the paf::Module
 * @param argp points to the paf::Module
 * @return SYS_PRX_RESIDENT always, so that the module stays loaded with its view
 */
int module_start(size_t args, void *argp)
{
    const int module = (args >= 4 && argp != NULL) ? *(const int *)argp : 0;
    if (module != 0)
    {
        Module_SetInterface(module, 1, kInterface);
    }
    return SYS_PRX_RESIDENT;
}

/**
 * Stops the module as paf unloads its view. Nothing of the module runs on its own, so its code may
 * go at once.
 * @param args unused
 * @param argp unused
 * @return SYS_PRX_STOP_OK always
 */
int module_stop(size_t args, void *argp)
{
    (void)args;
    (void)argp;
    return SYS_PRX_STOP_OK;
}
