// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Which set of the XMB's lists the app's folder row opens: the logged-in user's, or the signed-out
 * ones every user shares. A sign-out and every refresh of the lists switch it, so both go through
 * here.
 */
#pragma once

#include "sync/LocalStorage.h"
#include "xmb/XmbLists.h"

#include <string>

/**
 * Where a set of the XMB's lists goes, and how its rows start the app: only the set's folder
 * differs from set to set.
 * @param directory the set's folder: the user's save, or the signed-out lists in the game data
 */
XmbPlace MakeXmbPlace(const std::string &directory);

/** The lists a user signed out sees, which every user shares. */
extern const XmbPlace signedOutPlace;

/**
 * Has the XMB's folder row open a set of lists: through the folder Cobra maps to it, or without
 * Cobra, the set's own folder, which then stays as it is through later logins.
 * @param storage the console's hard disk
 * @param directory the set's folder: the user's save, or the signed-out lists
 */
void OpenListsInFolder(LocalStorage &storage, const std::string &directory);
