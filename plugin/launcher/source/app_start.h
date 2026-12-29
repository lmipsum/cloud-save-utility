// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Starting Cloud Save Utility the way its own icon starts it: the system's game_ext_plugin launches
 * the installed app, whatever disc or game is mounted.
 */

#ifndef CSU_APP_START_H
#define CSU_APP_START_H

#include "launcher_state.h"

/**
 * From the launcher's thread: has xmb_plugin load game_ext_plugin, whose load handler then starts
 * the app in paf's job. Nothing is asked while game_ext_plugin is loaded already, or once the
 * launcher tears down.
 * @param state the launcher's state, which counts the handler until it ran
 */
void app_start(launcher_state *state);

#endif
