// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/XmbRun.h"

#include "app/ListsFolder.h"
#include "app/SignInFlow.h"
#include "console/Cobra.h"
#include "console/ConsoleIdentity.h"
#include "console/ConsoleSettings.h"
#include "log/DebugLog.h"
#include "ui/CloudSaveText.h"
#include "xmb/XmbPick.h"
#include "xmb/XmbScripts.h"
#include "xmb/XmbView.h"
#include "xmb/XmbWrite.h"

#include "csu_paths.h"

#include <ctime>
#include <optional>

namespace
{
/**
 * Does what the XMB asked of saves: copies saves in the cloud to a user or a USB device, or moves
 * them to the Drive trash, or copies the logged-in user's saves to the cloud.
 * @param dialog shows the action's progress and its questions
 * @param run the user's part of the run
 * @param cloud the saves in the cloud, listed already, for the logged-in user, and where the hard
 *        disk's save folders the copy writes are registered
 * @param batch what was asked, and of which saves
 * @param changed receives whether the XMB's lists need an update
 * @param listed receives whether the browser lists the cloud as it is after the action
 * @return what came of it, as the user is told it; empty when a dialog told it
 */
Notice RunBatchAction(SyncDialog &dialog, const UserRun &run, UserCloudBrowser &cloud,
                      const XmbBatch &batch, bool &changed, bool &listed)
{
    SaveBrowser &browser = cloud.browser;
    listed = true;
    if (batch.action == XmbBatchAction::Delete)
    {
        return DeleteXmbSaves(browser, batch.names, dialog, &changed);
    }
    if (batch.action == XmbBatchAction::Upload)
    {
        const Notice notice = UploadXmbSaves(browser, UploadSource(batch), batch.names,
                                             batch.overwrites, dialog, &changed);
        // The lists are made from the browser's listing, which then has the saves that went;
        // unlisted, the lists are made from the cloud's own listing at the end of the run.
        listed = !changed || browser.Refresh();
        return notice;
    }
    const std::string destination = MakeCopySavedata(run.storage, batch);
    const bool own = CopiesToOwnSavedata(batch, run.user);
    const bool usb = batch.action == XmbBatchAction::CopyToUsb;
    // Another user's copies are made that user's, as this user's downloads are made this user's;
    // a USB device keeps saves as they are, as the system copies them there.
    const std::optional<SaveTarget> otherTarget =
        own || usb || destination.empty() ? std::nullopt : ReadSaveTarget(batch.destination);
    // The system registers only the hard disk's save folders. The user's own savedata takes the
    // browser's target and registry.
    NoSaveRegistry usbRegistry;
    const CopyPlace place{destination, otherTarget ? &*otherTarget : nullptr,
                          usb ? static_cast<SaveRegistry *>(&usbRegistry) : &cloud.records.registry,
                          usb};
    bool copied = false;
    const char *where = usb ? "the USB device" : own ? "your saved data" : "another user";
    const Notice notice =
        CopyXmbSaves(browser, batch.names, batch.overwrites, place, where, dialog, &copied);
    // The lists show how each save is on this user's part of the console only.
    changed = own && copied;
    return notice;
}
} // namespace

Notice RunXmbAction(const AppServices &services, const UserRun &run, Config &config,
                    const std::string &action, RunListing &listing)
{
    if (action == xmbSignIn)
    {
        return SignIn(services, run.save, config);
    }
    if (config.refreshToken.empty())
    {
        return Result("Sign in to Google Drive first.");
    }
    if (action == xmbSignOut)
    {
        return SignOut(services, run.storage, run.save, config);
    }
    if (action == xmbSync)
    {
        return RunSync(services, run, listing);
    }
    std::string folderId;
    XmbBatch batch;
    const bool picks = ReadXmbBatch(action, run.user, batch);
    if (!picks)
    {
        return Result(std::string());
    }
    // An upload creates the folder when it is missing, so that saves can go into it.
    if (!FindBackupFolder(services.drive, batch.action == XmbBatchAction::Upload, folderId))
    {
        return Problem(DriveFailureMessage(services));
    }
    listing.folderKnown = true;
    listing.folderId = folderId;
    UserCloudBrowser cloud(services.drive, run, services.launcher, folderId);
    if (folderId.empty())
    {
        return Result("There are no saves in the cloud.");
    }
    if (!cloud.browser.Refresh())
    {
        return Problem(DriveFailureMessage(services));
    }
    bool changed = false;
    bool listed = true;
    const Notice picked = RunBatchAction(services.dialog, run, cloud, batch, changed, listed);
    cloud.records.state.Stage();
    // Nothing copied to this user, moved to the trash or copied to the cloud: the saves show as the
    // lists have them.
    if (!changed)
    {
        listing.listsCurrent = true;
        return picked;
    }
    if (!listed)
    {
        return picked;
    }
    // A copy leaves the cloud as it was, the browser knows of a save it moved to the trash, and it
    // listed the cloud anew after an upload.
    // Telling how each save is on the console reads them, which takes a while.
    services.dialog.ShowPleaseWait();
    listing.games = XmbGames(cloud.browser, run.storage, run.savedata, ReadDateStyle());
    listing.gamesKnown = true;
    return picked;
}

bool RefreshXmb(const AppServices &services, const UserRun &run, const XmbPlace &userPlace,
                bool signedIn, const RunListing &listing)
{
    // How long it takes is logged, to tell what keeps the user waiting.
    const std::time_t started = services.clock.Seconds();
    std::vector<XmbGame> games = listing.games;
    if (signedIn && !listing.gamesKnown)
    {
        std::string folderId = listing.folderId;
        if (!listing.folderKnown && !FindBackupFolder(services.drive, false, folderId))
        {
            return run.save.Commit();
        }
        UserCloudBrowser cloud(services.drive, run, services.launcher, folderId);
        // A user who has never synced has no backup folder, and so no saves to list.
        if (!folderId.empty() && !cloud.browser.Refresh())
        {
            return run.save.Commit();
        }
        games = XmbGames(cloud.browser, run.storage, run.savedata, ReadDateStyle());
    }
    // A row needs Cobra to load the plugin that runs its script and starts the app.
    const bool rowsRun = CobraRuns();
    // Not known, the storage's free space and the account are left out rather than kept from a
    // run long gone.
    std::string freeSpace;
    std::string account;
    DriveAccount about;
    if (signedIn && services.drive.Account(about))
    {
        freeSpace = ShownFreeSpace(about.used, about.total);
        account = ShownAccount(about.displayName, about.emailAddress);
    }
    // Without the file, as before the user chose a view, the default one is listed.
    std::string view;
    run.storage.Read(signedOutPlace.viewFile, view);
    const XmbView chosen = ParseXmbView(view);
    WriteXmbLists(run.storage, signedOutPlace,
                  MakeXmbLists(signedOutPlace, false, rowsRun, std::string(), {}, chosen));
    if (signedIn)
    {
        WriteUserXmbLists(
            run.save, MakeXmbLists(userPlace, true, rowsRun, freeSpace, games, chosen, account));
    }
    // One commit for the lists and all the run staged before, as each takes the system seconds.
    const bool kept = run.save.Commit();
    // The folder row opens the user's lists only once they are written, and only from a folder the
    // launcher plugin knows for a list folder: it knows them by their length (list_files.h).
    const bool userLists = signedIn && kept;
    const bool listFolder = userPlace.directory.size() == CSU_LIST_FOLDER_LENGTH;
    if (!listFolder)
    {
        debugPrintf("RefreshXmb: %s is no list folder's length; the folder opens the signed-out "
                    "lists\n",
                    userPlace.directory.c_str());
    }
    OpenListsInFolder(run.storage,
                      userLists && listFolder ? userPlace.directory : signedOutPlace.directory);
    debugPrintf("RefreshXmb: the lists took %ld s\n",
                static_cast<long>(services.clock.Seconds() - started));
    return kept;
}
