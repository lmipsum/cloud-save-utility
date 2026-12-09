// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

#include <optional>
#include <string>

/**
 * Finds the PS3 user who is logged in, as the system tells it.
 * @return the user's folder name under /dev_hdd0/home, such as "00000001"; none when the system
 * cannot tell
 */
std::optional<std::string> FindLoggedInUser();

/**
 * Makes the directory where the app keeps a user's own files: the sign-in and the sync state.
 * @param storage the console's hard disk
 * @param profiles the directory that holds one directory per user, ending in a slash
 * @param user the user's folder name under /dev_hdd0/home
 * @return the directory
 */
std::string MakeProfileDirectory(LocalStorage &storage, const std::string &profiles,
                                 const std::string &user);
