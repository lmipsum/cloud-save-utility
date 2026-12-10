// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/Config.h"
#include "sync/UserSave.h"

#include <string>

/**
 * Keeps a sign-in in the user's save, in one write of it.
 * @param save the logged-in user's save, loaded
 * @param config the user's values, which take the sign-in once it is kept
 * @param refreshToken the Google refresh token the sign-in gave
 * @return false when the save could not be written: the save and config are then as before
 */
bool KeepSignIn(UserSave &save, Config &config, const std::string &refreshToken);

/**
 * Forgets the sign-in, and the user's lists with it, in one write of the user's save, so that the
 * folder row opens the signed-out lists; the sync state stays, for a sign-in again.
 * @param save the logged-in user's save, loaded
 * @param config the user's values, which drop the sign-in once it is forgotten
 * @return false when the save could not be written: the save and config are then as before
 */
bool ForgetSignIn(UserSave &save, Config &config);
