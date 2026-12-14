// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What the VSH has in front, as the launcher's thread decides it each round: the XMB, the app, or
 * another game. While another game runs the launcher keeps quiet (launcher.c): it arms nothing,
 * polls no file and leaves Triangle alone, as nothing of it serves that game, and the VSH's heap
 * and paf's job then belong to the game's system dialogs, such as a game data install. The app is a
 * game too, but one the launcher serves while it runs: its bars' "Cancel", its notifications and
 * its uninstall. A game is told by its title ID, which game_plugin knows; it is read once per game,
 * as soon as game_plugin has it.
 */

#ifndef CSU_GAME_FRONT_RULE_H
#define CSU_GAME_FRONT_RULE_H

#include <stdint.h>

/** What is in front. */
enum game_front
{
    /** The XMB: the VSH runs no game. */
    GAME_FRONT_XMB,
    /** The app. */
    GAME_FRONT_APP,
    /** Another game, or a game whose title ID is not known yet: the launcher keeps quiet. */
    GAME_FRONT_OTHER,
};

/** What the thread knows of the game in front. */
typedef struct
{
    /** Whether the game's title ID was read since it came to the front. */
    uint8_t known;
    /** The game it is then. */
    uint8_t front;
} game_front_watch;

/** Before the first look: no game known. */
void game_front_init(game_front_watch *watch);

/**
 * Whether this look needs the title ID of the game in front: only while a game runs whose title
 * ID was not read yet.
 * @param watch what the thread knows of the game in front
 * @param running_mode the VSH's cooperation mode, 0 on the XMB
 * @return 1 when the title ID is needed; else 0
 */
int game_front_needs_title(const game_front_watch *watch, uint32_t running_mode);

/**
 * One look.
 * @param watch what the thread knows of the game in front; updated
 * @param running_mode the VSH's cooperation mode, 0 on the XMB
 * @param title the title ID of the game in front, NUL-ended; NULL or empty when not read, or not
 *        known to game_plugin yet
 * @param app_title the app's title ID
 * @return what is in front; GAME_FRONT_OTHER for a game whose title ID is not known yet
 */
enum game_front game_front_step(game_front_watch *watch, uint32_t running_mode, const char *title,
                                const char *app_title);

#endif
