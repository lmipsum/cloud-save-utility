// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

#include <optional>
#include <string>

/**
 * Opens the app's game data, where it keeps the users' own files: a game data of the system's
 * (/dev_hdd0/game/CSUT00001DATA), which the Game Data Utility lists. It outlives the app, as a
 * reinstall keeps the sign-ins; the user deletes it in the utility. The first open makes it, with
 * the app's icon for the utility to show.
 * @param storage the console's hard disk
 * @return its USRDIR, without a slash at its end; none when the system did not open it
 */
std::optional<std::string> OpenGameData(LocalStorage &storage);
