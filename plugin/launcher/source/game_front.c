// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_front.h"

#include <stddef.h>
#include <stdint.h>

#include "csu_log.h"
#include "csu_paths.h"
#include "paf.h"
#include "vsh_plugins.h"

// game_plugin's interface 1, whose entry 8 fills a block with the game's info: its title ID at
// +4, the title at +0x14, as webMAN MOD's get_game_info reads them (include/init/vsh.h) with
// Mysis' game_plugin.h. A title ID has 9 characters; what follows them in its room is not known.
#define GAME_INTERFACE 1
#define GAME_INFO_ENTRY 8
#define GAME_INFO_BYTES 0x120
#define GAME_INFO_TITLE_ID 4
#define TITLE_ID_CHARS 9

/** vsh::GetCooperationMode (vshmain_EB757101): 0 while the XMB runs, else a game runs. */
uint32_t vsh_cooperation_mode(void);

/**
 * The title ID of the game in front, as game_plugin has it.
 * @param title receives it, NUL-ended; empty when game_plugin is not there or has none yet
 */
static void read_title(char title[TITLE_ID_CHARS + 1])
{
    title[0] = '\0';
    const int view = View_Find(VSH_GAME_PLUGIN);
    const void *const *entries =
        view != 0 ? (const void *const *)plugin_GetInterface(view, GAME_INTERFACE) : NULL;
    typedef int (*game_info)(void *info);
    const game_info info_of = entries != NULL ? (game_info)entries[GAME_INFO_ENTRY] : NULL;
    if (info_of == NULL)
    {
        return;
    }
    char info[GAME_INFO_BYTES] = {0};
    info_of(info);
    for (int i = 0; i < TITLE_ID_CHARS; ++i)
    {
        title[i] = info[GAME_INFO_TITLE_ID + i];
    }
    title[TITLE_ID_CHARS] = '\0';
}

enum game_front game_front_read(game_front_watch *watch)
{
    const uint32_t mode = vsh_cooperation_mode();
    char title[TITLE_ID_CHARS + 1] = "";
    const int needs_title = game_front_needs_title(watch, mode);
    if (needs_title)
    {
        read_title(title);
    }
    const enum game_front front = game_front_step(watch, mode, title, CSU_APP_FOLDER);
    if (needs_title && watch->known)
    {
        csu_log(front == GAME_FRONT_APP ? "game in front: the app" : "game in front: another one");
    }
    return front;
}
