// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The sign-in and sign-out rows' runs: Google's device sign-in, with a code the user enters on
 * another device, kept in the user's save for the next runs, and its undoing, which also has the
 * folder row open the signed-out lists.
 */
#pragma once

#include "app/AppServices.h"
#include "app/Config.h"
#include "sync/LocalStorage.h"
#include "sync/UserSave.h"
#include "ui/Notice.h"

/**
 * Signs the user in with a code to enter on another device, and stages the sign-in in the user's
 * save for the next runs, which the run commits at its end. The user may close the code's message
 * to stop; the app closing stops it too.
 * @param services the run's services: the sign-in takes the token, the dialog shows the code
 * @param save the user's save, where the sign-in is kept
 * @param config receives the sign-in
 * @return what came of it, as the user is told it
 */
Notice SignIn(const AppServices &services, UserSave &save, Config &config);

/**
 * Forgets the user's sign-in, so that the user may sign in again, with another account too
 * (ForgetSignIn()); the folder row then opens the signed-out lists.
 * @param services the run's services, whose sign-in drops the token
 * @param storage the console's hard disk
 * @param save the user's save, where the sign-in is kept
 * @param config the user's values, which drop the sign-in
 * @return what came of it, as the user is told it
 */
Notice SignOut(const AppServices &services, LocalStorage &storage, UserSave &save, Config &config);
