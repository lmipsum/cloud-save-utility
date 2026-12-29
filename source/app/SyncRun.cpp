// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/SyncRun.h"

#include "app/Messages.h"
#include "json/Json.h"
#include "sync/Sync.h"
#include "ui/CloudSaveText.h"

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
    std::size_t uploaded = 0;
    std::size_t downloaded = 0;
    std::size_t failed = 0;
    bool lost = false;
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
        records.state.Stage();
        notResigned = sync.NotResigned().size();
        uploaded = sync.UploadCount();
        downloaded = sync.DownloadCount();
        failed = sync.FailedCount();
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
    // Its dialog has told it already.
    if (full)
    {
        return Result(std::string());
    }
    if (dialog.Cancelled())
    {
        return Result("Sync cancelled.");
    }
    std::ostringstream text;
    text << "Sync completed: ";
    if (uploaded == 0 && downloaded == 0 && failed == 0)
    {
        text << "nothing to transfer.";
    }
    else
    {
        text << SaveCount(uploaded) << " uploaded, " << downloaded << " downloaded.";
    }
    if (notResigned == 0 && failed == 0)
    {
        return Result(text.str());
    }
    // The user must not miss a save that did not move, nor one a game may refuse.
    if (failed > 0)
    {
        text << "\n" << SaveCount(failed) << " could not be transferred; sync again.";
    }
    if (notResigned == 1)
    {
        text << "\nA save of another user was downloaded as it was, and the game may refuse it.";
    }
    else if (notResigned > 1)
    {
        text << "\n"
             << notResigned
             << " saves of other users were downloaded as they were, and the games may refuse "
                "them.";
    }
    return Problem(text.str());
}
