// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_start.h"

#include <stddef.h>

#include "csu_log.h"
#include "launcher_state.h"
#include "csu_plugin_paths.h"
#include "paf.h"
#include "vsh_plugins.h"

/**
 * @name xmb_plugin's plugin loader
 * xmb_plugin's interface that loads other plugins ('XMM0'), and game_ext_plugin's id among them,
 * as webMAN MOD's vsh/xmb_plugin.h describes them.
 * @{
 */
#define XMM0_INTERFACE 0x584d4d30
#define GAME_EXT_PLUGIN 0x16
/** @} */

/** The start of xmb_plugin's XMM0 interface. */
typedef struct
{
    int (*GetPluginIdByName)(const char *);
    char *(*GetPluginNameById)(int);
    int (*IsPluginViewAvailable)(int);
    /** Loads a plugin, then calls the handler once its view is up. */
    int (*LoadPlugin3)(int, void *, int);
} xmm0_interface;

/** game_ext_plugin's interface 1, entry 3: starts the installed game in a folder. */
typedef int (*select_by_folder)(const char *folder, int place);
#define SELECT_BY_FOLDER 3
/** select_by_folder's place: the folder is one in /dev_hdd0/game. */
#define HDD_GAME 2

/**
 * LoadPlugin3's handler, in paf's job: starts the app once game_ext_plugin is loaded. The
 * launcher's teardown waits for it.
 */
static void on_game_ext_loaded(void)
{
    const int view = View_Find("game_ext_plugin");
    void **entries = view != 0 ? (void **)plugin_GetInterface(view, 1) : NULL;
    if (entries == NULL)
    {
        csu_log("app not started: no game_ext_plugin interface");
    }
    else
    {
        ((select_by_folder)entries[SELECT_BY_FOLDER])(CSU_APP_FOLDER, HDD_GAME);
    }
    launcher_state_handler_ran(launcher_state_find());
}

void app_start(launcher_state *state)
{
    // Loaded already, it would not call the handler, and the request is dropped; the XMB unloads
    // it once the app has started, so the next request starts the app again.
    if (View_Find("game_ext_plugin") != 0)
    {
        csu_log("app not started: game_ext_plugin is loaded");
        return;
    }
    const int view = View_Find(VSH_XMB_PLUGIN);
    xmm0_interface *xmm0 =
        view != 0 ? (xmm0_interface *)plugin_GetInterface(view, XMM0_INTERFACE) : NULL;
    if (xmm0 == NULL)
    {
        csu_log("app not started: no xmb_plugin interface");
        return;
    }
    if (!launcher_state_hand_handler(state))
    {
        return;
    }
    // Whether LoadPlugin3 calls the handler when it fails is not known: it stays counted then.
    csu_log_value("game_ext_plugin load asked",
                  (uint32_t)xmm0->LoadPlugin3(GAME_EXT_PLUGIN, (void *)on_game_ext_loaded, 0));
}
