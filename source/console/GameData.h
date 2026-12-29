// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

/**
 * Opens the app's game data, CSU_DATA_DIR, where it keeps the files it makes as it runs: a game
 * data of the system's, which the Game Data Utility lists. It outlives the app, as a reinstall
 * keeps the sign-ins; the user deletes it in the utility. The first open makes it, with the app's
 * icon for the utility to show.
 * @param storage the console's hard disk
 * @return false when the system did not open it, or opened it elsewhere than CSU_DATA_DIR
 */
bool OpenGameData(LocalStorage &storage);
