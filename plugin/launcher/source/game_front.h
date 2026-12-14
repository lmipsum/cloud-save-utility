// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What the VSH has in front (game_front_rule.h), read as webMAN MOD reads it: the cooperation
 * mode from vshmain, and the title ID of the game in front from game_plugin's interface.
 */

#ifndef CSU_GAME_FRONT_H
#define CSU_GAME_FRONT_H

#include "game_front_rule.h"

/**
 * One look at what the VSH has in front, from the launcher's thread. The title ID is read only
 * while a game runs whose title ID is not known yet (game_front_needs_title).
 * @param watch what the thread knows of the game in front; updated
 * @return what is in front, as game_front_step decides it
 */
enum game_front game_front_read(game_front_watch *watch);

#endif
