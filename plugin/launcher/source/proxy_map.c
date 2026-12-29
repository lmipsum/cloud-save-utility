// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxy_map.h"

#include <stdint.h>
#include <sys/lv2_syscall.h>

#include "cobra_map.h"
#include "csu_file.h"
#include "csu_log.h"
#include "csu_paths.h"
#include "explore_query.h"
#include "list_files.h"
#include "sys_prx_for_user.h"
#include "webman_proxy.h"

/** The system's idle_plugin, the file Cobra maps. */
#define IDLE_PLUGIN "/dev_flash/vsh/module/idle_plugin.sprx"
/**
 * @name Cobra's syscall 8 with PS3MAPI's opcode, which names the VSH plugin in a slot
 * @{
 */
#define SYSCALL_COBRA 8
#define OPCODE_PS3MAPI 0x7777
#define PS3MAPI_GET_VSH_PLUGIN_INFO 0x0047
/** @} */
/** The VSH plugin slots Cobra has. */
#define VSH_PLUGIN_SLOTS 7
/** The module name webMAN MOD runs under. */
#define WEBMAN_NAME "WWWD"
/**
 * @name What PS3MAPI writes of a slot: its module's name and the file it was loaded from
 * @{
 */
#define PLUGIN_NAME_ROOM 32
#define PLUGIN_FILE_ROOM 512
/** @} */

/**
 * Asks Cobra for the plugin in a slot; an empty slot, or no PS3MAPI, leaves the name empty.
 * @param slot the slot, from 0
 * @param name receives the module's name; PLUGIN_NAME_ROOM, zeroed by the caller
 * @param file receives the file it was loaded from; PLUGIN_FILE_ROOM, zeroed by the caller
 */
static void slot_plugin(unsigned int slot, char *name, char *file)
{
    lv2syscall5(SYSCALL_COBRA, OPCODE_PS3MAPI, PS3MAPI_GET_VSH_PLUGIN_INFO, slot,
                (uint64_t)(uintptr_t)name, (uint64_t)(uintptr_t)file);
}

/** Whether webMAN MOD is among the VSH plugins, running or stopped. */
static int webman_in_slot(void)
{
    for (unsigned int slot = 0; slot < VSH_PLUGIN_SLOTS; ++slot)
    {
        char name[PLUGIN_NAME_ROOM] = {0};
        char file[PLUGIN_FILE_ROOM] = {0};
        slot_plugin(slot, name, file);
        name[PLUGIN_NAME_ROOM - 1] = '\0';
        if (_sys_strcmp(name, WEBMAN_NAME) == 0)
        {
            return 1;
        }
    }
    return 0;
}

/** Where the user is, as explore_plugin's query names the list. */
static enum xmb_place xmb_place_now(void)
{
    explore_url query;
    if (!explore_query_url(&query))
    {
        return XMB_PLACE_UNKNOWN;
    }
    char url[EXPLORE_URL_MAX];
    explore_url_copy(&query, url);
    return list_file_is_apps(url) ? XMB_PLACE_APP_LIST : XMB_PLACE_ELSEWHERE;
}

/**
 * Maps idle_plugin to a module, or back to the system's.
 * @param module the module's path; NULL for the system's idle_plugin
 */
static void map_idle_plugin(const char *module)
{
    cobra_map_path(IDLE_PLUGIN, module);
}

/** Does a step of proxy_map_rule.h. */
static void take_step(enum proxy_map_step step)
{
    if (step == PROXY_MAP_SET)
    {
        map_idle_plugin(CSU_PROXY_BUNDLED);
        csu_log("proxy: idle_plugin mapped to the app's");
    }
    else if (step == PROXY_MAP_RENEW)
    {
        map_idle_plugin(CSU_PROXY_BUNDLED);
    }
    else if (step == PROXY_MAP_WEBMAN)
    {
        map_idle_plugin(WEBMAN_PROXY_SPRX);
        csu_log("proxy: idle_plugin given to webMAN's proxy");
    }
    else if (step == PROXY_MAP_CLEAR)
    {
        map_idle_plugin(NULL);
        csu_log("proxy: idle_plugin is the system's again");
    }
}

void proxy_map_update(proxy_place *place, int webman_proxy_there)
{
    place->webman_in_slot = webman_in_slot();
    // Where the user is only matters while webMAN is there to take the place.
    const enum xmb_place where = place->webman_in_slot ? xmb_place_now() : XMB_PLACE_UNKNOWN;
    take_step(proxy_map_next(place->webman_in_slot, where, webman_proxy_there,
                             csu_file_exists(CSU_PROXY_BUNDLED), &place->mapped));
}

void proxy_map_release(proxy_place *place)
{
    take_step(
        proxy_map_teardown(webman_in_slot() && csu_file_exists(WEBMAN_PROXY_SPRX), &place->mapped));
}
