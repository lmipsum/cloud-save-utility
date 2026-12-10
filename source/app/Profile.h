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
 * Makes a directory of the app's for one user, such as where it keeps the user's own files.
 * @param storage the console's hard disk
 * @param parent the directory that holds one directory per user, ending in a slash
 * @param user the user's folder name under /dev_hdd0/home
 * @return the directory
 */
std::string MakeUserDirectory(LocalStorage &storage, const std::string &parent,
                              const std::string &user);
