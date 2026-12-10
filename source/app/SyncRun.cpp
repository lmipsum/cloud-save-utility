// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/SyncRun.h"

#include "app/Messages.h"
#include "json/Json.h"
#include "log/DebugLog.h"
#include "sync/Sync.h"

#include <cstddef>
#include <sstream>

bool FindBackupFolder(GoogleDrive &drive, bool create, std::string &folderId)
{
    Json folder;
    if (!drive.FindFolder(driveFolderName, "root", folder))
    {
        return false;
    }
    if (!folder.Has("id") && create)
    {
        folder = drive.CreateFolder(driveFolderName, "root");
        if (!folder.Has("id"))
        {
            return false;
        }
    }
    folderId = folder["id"].Str();
    return true;
}

const char *DriveFailureMessage(const AppServices &services)
{
    switch (services.drive.LastFailure())
    {
    case Failure::LocalFile:
        return localFileMessage;
    case Failure::Unreachable:
        return driveUnreachableMessage;
    default:
        return services.auth.SignInRefused() ? signInExpiredMessage : driveRefusedMessage;
    }
}

Notice RunSync(const AppServices &services, const UserRun &run, RunListing &listing)
{
    SyncDialog &dialog = services.dialog;
    dialog.Open();
    std::string folderId;
    std::size_t notResigned = 0;
    bool lost = false;
    bool stateKept = true;
    bool done = FindBackupFolder(services.drive, true, folderId);
    listing.folderKnown = done;
    listing.folderId = folderId;
    if (done)
    {
        // Without a state of its own every save starts without a base; the sync works it out.
        UserSyncRecords records(run, services.launcher);
        Sync sync(services.drive, records.state, run.storage, records.registry, dialog,
                  services.clock, folderId, run.savedata, run.work, run.target);
        done = sync.Run();
        lost = sync.Lost();
        // The bars are done with, or a question took their place: the rest is a wait.
        dialog.ShowPleaseWait();
        stateKept = records.state.Save();
        notResigned = sync.NotResigned().size();
    }
    const bool full = done && services.drive.IsFull();
    if (full)
    {
        dialog.ShowError(driveFullMessage);
        dialog.ShowPleaseWait();
    }
    if (!done)
    {
        return Problem(DriveFailureMessage(services));
    }
    if (lost)
    {
        return Problem(saveOutOfPlaceMessage);
    }
    if (!stateKept)
    {
        debugPrintf("RunSync: the sync state cannot be kept\n");
        return Problem(localFileMessage);
    }
    if (full)
    {
        return Result("The sync stopped: the Google storage is full.");
    }
    if (dialog.Cancelled())
    {
        return Result("The sync was stopped.");
    }
    if (notResigned == 1)
    {
        return Result("The sync is done; a save of another user was downloaded as it was, and "
                      "the game may refuse it.");
    }
    if (notResigned > 1)
    {
        std::ostringstream text;
        text << "The sync is done; " << notResigned
             << " saves of other users were downloaded as they were, and the games may refuse "
                "them.";
        return Result(text.str());
    }
    return Result("The sync is done.",
                  "{explore_plugin:msg_sync_with_server}: {explore_plugin:msg_completed_count}");
}
