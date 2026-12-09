// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxy_map.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdint.h>
#include <sys/lv2_syscall.h>
#include <sys/socket.h>

#include "csu_file.h"
#include "csu_log.h"
#include "csu_paths.h"
#include "csu_text.h"
#include "explore_query.h"
#include "list_files.h"
#include "sys_net.h"
#include "webman_proxy.h"

// Cobra's syscall 35 maps a path to another for the whole system, and a NULL target maps it back,
// as webMAN MOD maps idle_plugin to its proxy.
#define SYSCALL_MAP_PATH 35
#define IDLE_PLUGIN "/dev_flash/vsh/module/idle_plugin.sprx"
// Cobra's syscall 8 with PS3MAPI's opcode names the VSH plugin in a slot.
#define SYSCALL_COBRA 8
#define OPCODE_PS3MAPI 0x7777
#define PS3MAPI_GET_VSH_PLUGIN_INFO 0x0047
#define VSH_PLUGIN_SLOTS 7
// The module name webMAN MOD runs under.
#define WEBMAN_NAME "WWWD"
// webMAN's server, which its proxy hands the rows' actions to.
#define WEBMAN_PORT 80
// What PS3MAPI writes of a slot: its module's name and the file it was loaded from.
#define PLUGIN_NAME_ROOM 32
#define PLUGIN_FILE_ROOM 512

/** Asks Cobra for the plugin in a slot; an empty slot, or no PS3MAPI, leaves the name empty. */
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
        if (csu_text_equals(name, WEBMAN_NAME))
        {
            return 1;
        }
    }
    return 0;
}

/**
 * Whether webMAN's server takes a connection, as webMAN's proxy asks it before each action, and
 * as it blocks: without a server, the console's own address refuses at once.
 */
static int webman_answers(void)
{
    const int socket_id = sys_net_socket(AF_INET, SOCK_STREAM, 0);
    if (socket_id < 0)
    {
        return 0;
    }
    struct sockaddr_in server = {0};
    server.sin_len = sizeof server;
    server.sin_family = AF_INET;
    server.sin_port = htons(WEBMAN_PORT);
    server.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const int answered = sys_net_connect(socket_id, &server, sizeof server) == 0;
    sys_net_socketclose(socket_id);
    csu_log(answered ? "proxy: webMAN's server answers" : "proxy: webMAN's server refuses");
    return answered;
}

/** Where the user is, as explore_plugin's query names the list. */
static enum user_place user_place_now(void)
{
    explore_url query;
    if (!explore_query_url(&query))
    {
        return USER_PLACE_UNKNOWN;
    }
    char url[EXPLORE_URL_MAX];
    explore_url_copy(&query, url);
    return list_file_is_apps(url) ? USER_PLACE_APP_LIST : USER_PLACE_ELSEWHERE;
}

/** Maps idle_plugin to a module, or back to the system's with NULL. */
static void map_idle_plugin(const char *module)
{
    lv2syscall2(SYSCALL_MAP_PATH, (uint64_t)(uintptr_t)IDLE_PLUGIN, (uint64_t)(uintptr_t)module);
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
    const int in_slot = webman_in_slot();
    // Where the user is only matters while webMAN is there to ask.
    const enum user_place user = in_slot ? user_place_now() : USER_PLACE_UNKNOWN;
    const int webman_runs = proxy_map_webman_runs(in_slot, user, &place->webman, webman_answers);
    take_step(proxy_map_next(webman_runs, webman_proxy_there, csu_file_exists(CSU_PROXY_BUNDLED),
                             &place->mapped));
}

void proxy_map_release(proxy_place *place)
{
    take_step(proxy_map_teardown(&place->mapped));
}
