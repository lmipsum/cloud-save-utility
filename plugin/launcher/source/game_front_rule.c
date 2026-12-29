// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_front_rule.h"

#include "sys_prx_for_user.h"

#include <stddef.h>

void game_front_init(game_front_watch *watch)
{
    const game_front_watch none = {0, GAME_FRONT_XMB};
    *watch = none;
}

int game_front_needs_title(const game_front_watch *watch, uint32_t running_mode)
{
    return running_mode != 0 && !watch->known;
}

enum game_front game_front_step(game_front_watch *watch, uint32_t running_mode, const char *title,
                                const char *app_title)
{
    if (running_mode == 0)
    {
        // The game ended: the next one is told anew.
        game_front_init(watch);
        return GAME_FRONT_XMB;
    }
    if (!watch->known && title != NULL && title[0] != '\0')
    {
        watch->known = 1;
        watch->front =
            (uint8_t)(_sys_strcmp(title, app_title) == 0 ? GAME_FRONT_APP : GAME_FRONT_OTHER);
    }
    // Until its title ID is known, a game is taken for another one.
    return watch->known ? (enum game_front)watch->front : GAME_FRONT_OTHER;
}
