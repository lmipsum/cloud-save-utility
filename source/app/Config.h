// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/UserSave.h"

#include <string>

/** The name of the user's sign-in in the user's save. */
const char configFile[] = "CONFIG.DAT";

/** What the app keeps of a user between runs: the sign-in and where the backup is. */
struct Config
{
    /** The Google refresh token; empty when nobody has signed in. */
    std::string refreshToken;
    /** The Drive id of the Cloud Save Utility folder; "root" until it is known. */
    std::string rootFolderId = "root";
};

/**
 * Reads the user's sign-in from the user's save.
 * @param save the user's save, loaded
 * @param config receives the saved values; untouched when there are none
 * @return false when the save has no sign-in, as when the user is signed out
 */
bool LoadConfig(const UserSave &save, Config &config);

/**
 * Stages the user's sign-in in the user's save; signed out, it stages its delete.
 * @param save the user's save, which the caller commits
 * @param config the values to keep
 */
void SaveConfig(UserSave &save, const Config &config);
