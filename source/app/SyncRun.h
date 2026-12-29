// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The sync row's action, and what it shares with the XMB's other actions on the backup in Drive:
 * finding the backup folder, telling the user why a request failed, and noting what an action found
 * in the cloud already, so that the XMB's lists need not ask Drive again.
 */
#pragma once

#include "app/AppServices.h"
#include "app/UserRun.h"
#include "drive/GoogleDrive.h"
#include "ui/Notice.h"
#include "xmb/XmbLists.h"

#include <string>
#include <vector>

/** What a run's action found in the cloud already, which the XMB's lists need not ask again. */
struct RunListing
{
    /** Whether the backup folder is known: its id, or that there is none. */
    bool folderKnown = false;
    /** The backup folder's id; empty when there is none. */
    std::string folderId;
    /** Whether games holds the saves in the cloud as they are after the action. */
    bool gamesKnown = false;
    /** The saves in the cloud as the XMB's lists show them; read only when gamesKnown. */
    std::vector<XmbGame> games;
    /** Whether the action changed nothing the lists show, so they need no update. */
    bool listsCurrent = false;
};

/**
 * Finds the Cloud Save Utility folder in the user's Drive.
 * @param drive the user's Drive
 * @param create whether to create it when it is not there
 * @param folderId receives its id; empty when it is not there and was not to be created
 * @return false when Drive could not be asked
 */
bool FindBackupFolder(GoogleDrive &drive, bool create, std::string &folderId);

/**
 * The likely cause of the last failed Drive request, as the user reads it.
 * @param services the run's Drive and sign-in, which know how the request failed
 */
const char *DriveFailureMessage(const AppServices &services);

/**
 * Brings the user's saves and their backup in line, and stages the sync state it ends with for the
 * run's commit of the user's save. The dialog shows the sync's progress and is closed when it
 * returns.
 * @param services the run's services
 * @param run the user's part of the run
 * @param listing receives whether the backup folder is known, and its id
 * @return what came of it, as the user is told it
 */
Notice RunSync(const AppServices &services, const UserRun &run, RunListing &listing);
