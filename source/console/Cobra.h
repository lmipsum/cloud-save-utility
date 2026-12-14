// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

/**
 * Whether the console runs Cobra, which loads the plugins its boot list names; without it the
 * XMB's rows cannot start the app.
 */
bool CobraRuns();

/**
 * Restarts the console so the system does not say at the next start that it was not turned off
 * properly; it does not return when the system takes the request.
 */
void RestartConsole();

/**
 * Maps the folder the XMB's folder row opens (CSU_CURRENT_DIR) to a set of lists, as the launcher
 * plugin does as a user logs in (plugin/launcher/source/current_lists.h).
 * @param directory the set's folder: the user's save, or the signed-out lists
 * @return false when not mapped, as without Cobra
 */
bool MapCurrentLists(const std::string &directory);
