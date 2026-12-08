// SPDX-License-Identifier: GPL-3.0-or-later
// Starting Cloud Save Utility the way its own icon starts it: the system's game_ext_plugin launches
// the installed app, whatever disc or game is mounted.

#ifndef CSU_APP_START_H
#define CSU_APP_START_H

#include "launcher_state.h"

/**
 * Has game_ext_plugin loaded, which then starts the app; paf's handler is counted in the
 * launcher's state, and none is handed once the launcher tears down.
 */
void app_start(launcher_state *state);

#endif
