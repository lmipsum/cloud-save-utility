// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What a row of the XMB asked the app for, and the XMB's lists written anew after it. The rows'
 * actions on saves in the cloud (copy, delete, upload) are done here; the sign-in, sign-out and
 * sync rows go to their own runs. Every run refreshes the lists, so that the XMB shows the cloud as
 * the run left it.
 */
#pragma once

#include "app/AppServices.h"
#include "app/Config.h"
#include "app/SyncRun.h"
#include "app/UserRun.h"
#include "ui/Notice.h"
#include "xmb/XmbLists.h"

#include <string>

/**
 * Does what a row of the XMB asked for; what it changed of the sync state and the sign-in is staged
 * in the user's save for the run's one commit (RefreshXmb()), except a sign-out, which commits its
 * own.
 * @param services the run's services
 * @param run the user's part of the run; its save is where the sign-in and the sync state are kept
 * @param config the user's values, which a sign-in or sign-out changes
 * @param action the action the row left
 * @param listing receives what the action found in the cloud
 * @return what came of it, as the user is told it; empty for an action this app does not know
 */
Notice RunXmbAction(const AppServices &services, const UserRun &run, Config &config,
                    const std::string &action, RunListing &listing);

/**
 * Lists the saves in the cloud for the XMB anew: the signed-out lists, which every run writes, and
 * the user's own when signed in. The folder row then opens the user's, once written, or the
 * signed-out ones. When the saves cannot be listed the XMB keeps the lists it has, which are better
 * than none. Either way the user's save is committed, with what the run staged in it before.
 * @param services the run's services
 * @param run the user's part of the run; its save holds the user's lists
 * @param userPlace where the user's lists are
 * @param signedIn whether the user is signed in, without which only the sign-in row is listed
 * @param listing what the run's action found in the cloud already
 * @return false when the user's save could not be written
 */
bool RefreshXmb(const AppServices &services, const UserRun &run, const XmbPlace &userPlace,
                bool signedIn, const RunListing &listing);
