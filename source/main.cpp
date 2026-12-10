// SPDX-License-Identifier: GPL-3.0-or-later
/*
# Playstation 3 Cloud Drive
# Copyright (C) 2013-2014 Mohammad Haseeb aka MHAQS
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program. If not, see <http://www.gnu.org/licenses/>.
#
*/

#include <iostream>
#include <cstdio>
#include <string.h>

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <malloc.h>

#include <lv2/syscalls.h>
#include <lv2/thread.h>
#include <sys/systime.h>
#include <sys/file.h>
#include <sys/thread.h>

#include <sysutil/sysutil.h>
#include <sysutil/save.h>

#include <net/net.h>
#include <net/netctl.h>
#include <netinet/in.h>
#include <atomic>
#include <optional>
#include <sstream>

#include "auth/ClientCredentials.h"
#include "drive/GoogleDrive.h"
#include "app/Files.h"
#include "app/Config.h"
#include "app/ConsoleSaveStore.h"
#include "app/UserSignIn.h"
#include "auth/GoogleDeviceAuth.h"
#include "net/HttpClient.h"
#include "app/CloudSaveText.h"
#include "app/Cobra.h"
#include "app/CancelHintRequest.h"
#include "app/ConsoleStorage.h"
#include "app/ConsoleIdentity.h"
#include "app/ConsoleSettings.h"
#include "app/FolderIcons.h"
#include "app/GameData.h"
#include "app/NetworkStart.h"
#include "app/Profile.h"
#include "app/LauncherSetup.h"
#include "app/Notice.h"
#include "app/SaveRegisterRequest.h"
#include "app/Uninstall.h"
#include "app/XmbInstall.h"
#include "app/XmbWrite.h"
#include "app/XmbPick.h"
#include "app/ZlibCompress.h"
#include "sync/Clock.h"
#include "sync/SaveBrowser.h"
#include "sync/SaveScanner.h"
#include "sync/Sync.h"
#include "sync/SyncState.h"
#include "json/Json.h"
#include "app/DebugLog.h"
#include "app/Paths.h"
#include "ui/BlankScreen.h"
#include "ui/SyncDialog.h"
#include "ui/TransferBar.h"

#include "csu_paths.h"

// Uploads that run at once; Drive takes about a second to answer each, and these waits
// overlap. Eight went 1.5 times as fast as four, with no request refused.
const unsigned int parallelUploads = 8;
const unsigned int microsecondsPerSecond = 1000000;
// How often a wait checks whether the user has closed the sign-in message.
const unsigned int backPollMicroseconds = 100000;

HttpClient http;
GoogleDeviceAuth googleAuth(http);
GoogleDrive drive(http, googleAuth, parallelUploads, MakeTransferBar());

// The app thread and the main thread both use this flag.
std::atomic<int> exitapp(0);

const SystemClock systemClock;
NetworkStart networkStart(exitapp);

const char targetUnknownMessage[] = "This PS3's or the user's ids cannot be read, so saves of "
                                    "other users are downloaded as they are.";

/**
 * Where a set of the XMB's lists goes, and how their rows start the app: the launch request is the
 * file plugin/launcher waits for.
 * @param directory the set's folder: the user's save, or the signed-out lists in the game data
 */
XmbPlace MakeXmbPlace(const std::string &directory)
{
    return XmbPlace{directory,          CSU_LIST_DIR,      CSU_SCRIPT_DIR,     CSU_ACTION_FILE,
                    CSU_LAUNCH_REQUEST, CSU_CLOUD_PICTURE, CSU_FOLDER_PICTURE, CSU_VIEW_FILE};
}
// The lists a user signed out sees, which every user shares.
const XmbPlace signedOutPlace = MakeXmbPlace(CSU_SIGNED_OUT_DIR);
// The app's folder pictures on the system's own folder, as the XMB's group view draws a game's
// folder with the game's icon on it: the Cloud Storage row's cloud pressed into it, the Game
// column row's cut out of it.
const char systemFolderRco[] = "/dev_flash/vsh/resource/explore_category_game.rco";
const char systemFolderTexture[] = "item_tex_plain_folder";
const std::vector<FolderIcon> folderIcons{
    {CSU_CLOUD_PICTURE, APP_DIR CSU_CLOUD_PICTURE_NAME, 178, 29, 41, 121, CloudLook::Pressed},
    {CSU_FOLDER_PICTURE, APP_DIR CSU_FOLDER_PICTURE_NAME, 128, 20, 29, 88, CloudLook::Cut}};
// The plugin the rows start the app through, which Cobra loads as the console starts.
const LauncherPlace launcherPlace{CSU_LAUNCHER_BUNDLED, "/dev_hdd0/boot_plugins.txt",
                                  CSU_BACKUP_DIR, CSU_LAUNCHER_LOADED};
// The states the launcher plugin keeps in CSU_TMP_DIRECTORY, which it deletes itself once the
// uninstall's request came and it tore all down: while it runs, the uninstall leaves them, and
// waits for that before it offers the restart, at most so long.
const std::vector<std::string> launcherStates{CSU_LAUNCHER_STATE, CSU_PAD_STATE,
                                              CSU_LAUNCHER_LOADED};
// What the launcher deletes as it tears down: its states and the uninstall's request.
const std::vector<std::string> launcherFiles{CSU_LAUNCHER_STATE, CSU_PAD_STATE, CSU_LAUNCHER_LOADED,
                                             CSU_UNINSTALL_REQUEST};
const unsigned int launcherTeardownPollMicroseconds = 100000;
const unsigned int launcherTeardownWaitMicroseconds = 10 * microsecondsPerSecond;
// What the app asks before it takes its part of the system off the console, and before a restart.
const char uninstallQuestion[] =
    "Remove Cloud Save Utility's XMB entries and helper from this PS3? You "
    "can then delete the application.";
const char restartQuestion[] = "Restart the PS3 now?";
// What shows while the uninstall waits for the launcher to tear down.
const char teardownWaiting[] = "Please wait.";
const char launcherSetUp[] = "Cloud Save Utility has set up its XMB helper. ";
// The dialog's hard disk, for its ask for "Cancel".
ConsoleStorage dialogStorage;
CancelHintRequest cancelHint(dialogStorage, CSU_CANCEL_HINT_REQUEST);
SyncDialog syncDialog(exitapp, cancelHint);
// Whether the launcher plugin runs, and so can show notifications: it is set up unchanged since
// the console started, and has taken every notification so far.
bool launcherRuns = false;
// How long the launcher plugin takes at most to take a notification: two of its polls.
const unsigned int notificationWaitMicroseconds = 700000;

/**
 * Where a run registers the saves it downloads: through the launcher plugin while it runs, as for
 * notifications. Without it nothing takes the request, which would only grow, so then nothing is
 * registered.
 */
class DownloadRegistry : public SaveRegistry
{
  public:
    explicit DownloadRegistry(ConsoleStorage &storage) : m_request(storage, CSU_REGISTER_REQUEST) {}

    void Register(const std::string &folder) override
    {
        if (launcherRuns)
        {
            m_request.Register(folder);
        }
    }

  private:
    SaveRegisterRequest m_request;
};

const char driveFullMessage[] = "Your Google storage is full, so some saves were not backed up. "
                                "Free up space in Google Drive, then sync again.";
const char driveUnreachableMessage[] = "Cannot reach Google Drive. Check the network.";
const char driveRefusedMessage[] = "Google Drive refused a request. Try again later.";
const char signInExpiredMessage[] =
    "The Google sign-in is no longer valid. Sign out, then sign in again.";
const char localFileMessage[] =
    "Cloud Save Utility cannot write to the PS3 hard disk. Check the free space.";
const char unknownUserMessage[] = "Cloud Save Utility cannot tell which user is logged in.";

typedef struct
{
    uint32_t total;
    uint32_t avail;
} _meminfo;
_meminfo meminfo;

void get_free_memory()
{
    lv2syscall1(SYSCALL_MEMORY_GET_USER_MEMORY_SIZE, (uint64_t)&meminfo);
}

void sysevent_callback(u64 status, u64 param, void *userdata)
{
    networkStart.OnSystemEvent(status);
    switch (status)
    {
    case SYSUTIL_EXIT_GAME:
        exitapp = 1;
        break;
    }
}

/** The likely cause of the last failed Drive request, as the user reads it. */
const char *driveFailureMessage()
{
    switch (drive.LastFailure())
    {
    case Failure::LocalFile:
        return localFileMessage;
    case Failure::Unreachable:
        return driveUnreachableMessage;
    default:
        return googleAuth.SignInRefused() ? signInExpiredMessage : driveRefusedMessage;
    }
}

/**
 * Shows why the app cannot go on, and closes the dialog once the user has read that; the app then
 * goes on to its end.
 * @param message why, as the user is told it
 */
void stopWith(const std::string &message)
{
    syncDialog.ShowError(message);
    syncDialog.Close();
}

/**
 * Signs the user in with a code to enter on another device, and keeps the sign-in for the next
 * runs. The user may close the code's message to stop.
 * @param save the user's save, where the sign-in is kept
 * @param config receives the sign-in
 * @return what came of it, as the user is told it
 */
Notice signIn(UserSave &save, Config &config)
{
    syncDialog.ShowWaiting("Asking Google for a sign-in code...");
    const std::string code = googleAuth.Start();
    if (code.empty())
    {
        return Problem("Cannot reach Google. Check the network.");
    }
    if (syncDialog.WaitingClosed())
    {
        return Result("Sign-in cancelled.");
    }
    if (!syncDialog.ShowWaiting("On a phone or computer, open " + googleAuth.VerificationUrl() +
                                " and enter this code:\n\n" + code))
    {
        return Result("Sign-in cancelled.");
    }
    GoogleDeviceAuth::Status status = GoogleDeviceAuth::Pending;
    while (status == GoogleDeviceAuth::Pending)
    {
        // Google asks for seconds between polls; the user should not wait that long to go back.
        for (unsigned int waited = 0;
             waited < googleAuth.PollIntervalSeconds() * microsecondsPerSecond;
             waited += backPollMicroseconds)
        {
            if (exitapp != 0 || syncDialog.WaitingClosed())
            {
                syncDialog.Close();
                return Result("Sign-in cancelled.");
            }
            sysUsleep(backPollMicroseconds);
        }
        status = googleAuth.Poll();
    }
    syncDialog.Close();
    if (status != GoogleDeviceAuth::Approved)
    {
        return Problem("The sign-in did not go through. Try again.");
    }
    if (!KeepSignIn(save, config, googleAuth.RefreshToken()))
    {
        // Not kept, the sign-in is not this run's either: the next run would not know it.
        googleAuth.SetRefreshToken(config.refreshToken);
        return Problem(localFileMessage);
    }
    return Result("Signed in.", "{system_plugin:msg_sigined_in}");
}

/**
 * Has the XMB's folder row open a set of lists: through the folder Cobra maps to it, or without
 * Cobra, the set's own folder, which then stays as it is through later logins.
 * @param storage the console's hard disk
 * @param directory the set's folder: the user's save, or the signed-out lists
 */
void openListsInFolder(LocalStorage &storage, const std::string &directory)
{
    WriteXmbFolder(storage, signedOutPlace,
                   MapCurrentLists(directory) ? std::string(CSU_CURRENT_DIR) : directory);
}

/**
 * Forgets the user's sign-in, so that the user may sign in again, with another account too
 * (ForgetSignIn()).
 * @param storage the console's hard disk
 * @param save the user's save, where the sign-in is kept
 * @param config the user's values, which drop the sign-in
 * @return what came of it, as the user is told it
 */
Notice signOut(LocalStorage &storage, UserSave &save, Config &config)
{
    if (!ForgetSignIn(save, config))
    {
        return Problem(localFileMessage);
    }
    // The user's lists are gone: the folder row opens the signed-out ones, even if the user quits.
    openListsInFolder(storage, signedOutPlace.directory);
    googleAuth.SetRefreshToken(std::string());
    return Result("Signed out.", "{system_plugin:msg_signed_out}");
}

/**
 * Finds the Cloud Save Utility folder in the user's Drive.
 * @param create whether to create it when it is not there
 * @param folderId receives its id; empty when it is not there and was not to be created
 * @return false when Drive could not be asked
 */
bool findBackupFolder(bool create, std::string &folderId)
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

/** What a run's action found in the cloud already, which the XMB's lists need not ask again. */
struct RunListing
{
    /** Whether the backup folder is known: its id, or that there is none. */
    bool folderKnown = false;
    /** The backup folder's id; empty when there is none. */
    std::string folderId;
    /** Whether games holds the saves in the cloud as they are after the action. */
    bool gamesKnown = false;
    std::vector<XmbGame> games;
    /** Whether the action changed nothing the lists show, so they need no update. */
    bool listsCurrent = false;
};

/**
 * Brings the user's saves and their backup in line, and keeps the sync state it ends with.
 * @param save the user's save, where the sync state is kept
 * @param work the user's work directory
 * @param listing receives the backup folder
 * @return what came of it, as the user is told it
 */
Notice runSync(ConsoleStorage &storage, UserSave &save, const std::string &work,
               const std::string &savedata, const SaveTarget *target, RunListing &listing)
{
    syncDialog.Open();
    std::string folderId;
    std::size_t notResigned = 0;
    bool done = findBackupFolder(true, folderId);
    listing.folderKnown = done;
    listing.folderId = folderId;
    if (done)
    {
        // Without a state of its own every save starts without a base; the sync works it out.
        SyncState state(save);
        state.Load();
        DownloadRegistry registry(storage);
        Sync sync(drive, state, storage, registry, syncDialog, systemClock, folderId, savedata,
                  work, target);
        done = sync.Run();
        state.Save();
        notResigned = sync.NotResigned().size();
    }
    const bool full = done && drive.IsFull();
    if (full)
    {
        syncDialog.ShowError(driveFullMessage);
    }
    syncDialog.Close();
    if (!done)
    {
        return Problem(driveFailureMessage());
    }
    if (full)
    {
        return Result("The sync stopped: the Google storage is full.");
    }
    if (syncDialog.Cancelled())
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

/**
 * Lists the saves in the cloud for the XMB anew: the signed-out lists, which every run writes, and
 * the user's own when signed in. The folder row then opens the user's, once written, or the
 * signed-out ones. When the saves cannot be listed the XMB keeps the lists it has, which are better
 * than none.
 * @param save the user's save, which holds the user's lists
 * @param userPlace where the user's lists are
 * @param signedIn whether the user is signed in, without which only the sign-in row is listed
 * @param listing what the run's action found in the cloud already
 */
void refreshXmb(ConsoleStorage &storage, UserSave &save, const XmbPlace &userPlace,
                const std::string &work, const std::string &savedata, const SaveTarget *target,
                bool signedIn, const RunListing &listing)
{
    // How long it takes is logged, to tell what keeps the user waiting.
    const std::time_t started = systemClock.Seconds();
    std::vector<XmbGame> games = listing.games;
    if (signedIn && !listing.gamesKnown)
    {
        std::string folderId = listing.folderId;
        if (!listing.folderKnown && !findBackupFolder(false, folderId))
        {
            return;
        }
        SyncState state(save);
        state.Load();
        DownloadRegistry registry(storage);
        SaveBrowser browser(drive, state, storage, registry, folderId, savedata, work, target);
        // A user who has never synced has no backup folder, and so no saves to list.
        if (!folderId.empty() && !browser.Refresh())
        {
            return;
        }
        games = XmbGames(browser, storage, savedata, ReadDateStyle());
    }
    // A row needs Cobra to load the plugin that runs its script and starts the app.
    const bool rowsRun = CobraRuns();
    // Not known, the storage's free space and the account are left out rather than kept from a
    // run long gone.
    std::string freeSpace;
    std::string account;
    DriveAccount about;
    if (signedIn && drive.Account(about))
    {
        freeSpace = ShownFreeSpace(about.used, about.total);
        account = ShownAccount(about.displayName, about.emailAddress);
    }
    // Without the file, as before the user chose a view, the default one is listed.
    std::string view;
    storage.Read(signedOutPlace.viewFile, view);
    const XmbView chosen = ParseXmbView(view);
    WriteXmbLists(storage, signedOutPlace,
                  MakeXmbLists(signedOutPlace, false, rowsRun, std::string(), {}, chosen));
    WriteXmbScripts(storage, signedOutPlace);
    // The folder row opens the user's lists only once they are written, and only from a folder the
    // launcher plugin knows for a list folder: it knows them by their length (list_files.h).
    const bool userLists =
        signedIn && WriteUserXmbLists(save, MakeXmbLists(userPlace, true, rowsRun, freeSpace, games,
                                                         chosen, account));
    const bool listFolder = userPlace.directory.size() == CSU_LIST_DIR_LENGTH;
    if (!listFolder)
    {
        debugPrintf("refreshXmb: %s is no list folder's length; the folder opens the signed-out "
                    "lists\n",
                    userPlace.directory.c_str());
    }
    openListsInFolder(storage,
                      userLists && listFolder ? userPlace.directory : signedOutPlace.directory);
    debugPrintf("refreshXmb: the lists took %ld s\n",
                static_cast<long>(systemClock.Seconds() - started));
}

/**
 * Does what the XMB asked of saves: copies saves in the cloud to a user or a USB device, or moves
 * them to the Drive trash, or copies the logged-in user's saves to the cloud.
 * @param storage the console's disks
 * @param browser the saves in the cloud, listed already, for the logged-in user
 * @param registry where the hard disk's save folders the copy writes are registered
 * @param batch what was asked, and of which saves
 * @param savedata the logged-in user's savedata directory
 * @param changed receives whether the XMB's lists need an update
 * @param listed receives whether the browser lists the cloud as it is after the action
 * @return what came of it, as the user is told it; empty when a dialog told it
 */
Notice runBatchAction(ConsoleStorage &storage, SaveBrowser &browser, SaveRegistry &registry,
                      const XmbBatch &batch, const std::string &savedata, bool &changed,
                      bool &listed)
{
    listed = true;
    if (batch.action == XmbBatchAction::Delete)
    {
        return DeleteXmbSaves(browser, batch.names, syncDialog, &changed);
    }
    if (batch.action == XmbBatchAction::Upload)
    {
        const Notice notice = UploadXmbSaves(browser, UploadSource(batch), batch.names,
                                             batch.overwrites, syncDialog, &changed);
        // The lists are made from the browser's listing, which then has the saves that went;
        // unlisted, the lists are made from the cloud's own listing at the end of the run.
        listed = !changed || browser.Refresh();
        return notice;
    }
    const std::string destination = MakeCopySavedata(storage, batch);
    const bool own = destination == savedata;
    const bool usb = batch.action == XmbBatchAction::CopyToUsb;
    // Another user's copies are made that user's, as this user's downloads are made this user's;
    // a USB device keeps saves as they are, as the system copies them there.
    const std::optional<SaveTarget> otherTarget =
        own || usb || destination.empty() ? std::nullopt : ReadSaveTarget(batch.destination);
    // The system registers only the hard disk's save folders. The user's own savedata takes the
    // browser's target and registry.
    NoSaveRegistry usbRegistry;
    const CopyPlace place{destination, otherTarget ? &*otherTarget : nullptr,
                          usb ? static_cast<SaveRegistry *>(&usbRegistry) : &registry, usb};
    bool copied = false;
    const Notice notice = CopyXmbSaves(browser, batch.names, place, syncDialog, &copied);
    // The lists show how each save is on this user's part of the console only.
    changed = own && copied;
    return notice;
}

/**
 * Does what a row of the XMB asked for; what it changed of the sync state is kept once it ends.
 * @param save the user's save, where the sign-in and the sync state are kept
 * @param work the user's work directory
 * @param action the action the row left
 * @param listing receives what the action found in the cloud
 * @return what came of it, as the user is told it; empty for an action this app does not know
 */
Notice runXmbAction(ConsoleStorage &storage, UserSave &save, const std::string &work,
                    const std::string &savedata, const SaveTarget *target, Config &config,
                    const std::string &action, RunListing &listing)
{
    if (action == xmbSignIn)
    {
        return signIn(save, config);
    }
    if (config.refreshToken.empty())
    {
        return Result("Sign in to Google Drive first.",
                      "{explore_plugin:msg_error_cannot_operate_signin_pls}");
    }
    if (action == xmbSignOut)
    {
        return signOut(storage, save, config);
    }
    if (action == xmbSync)
    {
        return runSync(storage, save, work, savedata, target, listing);
    }
    std::string folderId;
    XmbBatch batch;
    const bool picks = ReadXmbBatch(action, batch);
    if (!picks)
    {
        return Result(std::string());
    }
    // An upload creates the folder when it is missing, so that saves can go into it.
    if (!findBackupFolder(batch.action == XmbBatchAction::Upload, folderId))
    {
        return Problem(driveFailureMessage());
    }
    listing.folderKnown = true;
    listing.folderId = folderId;
    SyncState state(save);
    state.Load();
    DownloadRegistry registry(storage);
    SaveBrowser browser(drive, state, storage, registry, folderId, savedata, work, target);
    if (folderId.empty())
    {
        return Result("There are no saves in the cloud.", "{explore_plugin:msg_error_no_savedata}");
    }
    if (!browser.Refresh())
    {
        return Problem(driveFailureMessage());
    }
    bool changed = false;
    bool listed = true;
    const Notice picked =
        runBatchAction(storage, browser, registry, batch, savedata, changed, listed);
    state.Save();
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
    syncDialog.ShowWaiting("Updating the list...");
    listing.games = XmbGames(browser, storage, savedata, ReadDateStyle());
    listing.gamesKnown = true;
    return picked;
}

/**
 * Tells the user what came of something: a notification for a result, while the launcher plugin
 * runs to show it; a dialog for a problem, which should not be missed, or without the plugin.
 * @param storage the console's hard disk
 * @param notice what to tell
 */
void tell(ConsoleStorage &storage, const Notice &notice)
{
    if (notice.text.empty())
    {
        return;
    }
    if (!notice.problem && launcherRuns &&
        storage.Append(CSU_NOTIFY_REQUEST, NotificationLine(notice) + "\n"))
    {
        // The plugin takes it at once, unless the user put off the restart that loads it; then
        // the rest of the run tells in dialogs.
        FileStatus left;
        for (unsigned int waited = 0; waited < notificationWaitMicroseconds;
             waited += backPollMicroseconds)
        {
            sysUsleep(backPollMicroseconds);
            if (!storage.Status(CSU_NOTIFY_REQUEST, left))
            {
                return;
            }
        }
        storage.Remove(CSU_NOTIFY_REQUEST);
        launcherRuns = false;
    }
    syncDialog.ShowInfo(notice.text);
}

/**
 * Puts the plugin the XMB's rows start the app through in place. Without Cobra nothing loads it,
 * which the user is told once.
 * @param storage the console's hard disk
 * @return whether it changed, so that only a restart of the console loads it
 */
bool setUpLauncher(ConsoleStorage &storage)
{
    if (!CobraRuns())
    {
        FileStatus told;
        if (!storage.Status(COBRA_MISSING_TOLD, told))
        {
            syncDialog.ShowInfo("The XMB rows of Cloud Save Utility need a CFW with Cobra.");
            storage.Write(COBRA_MISSING_TOLD, "");
        }
        return false;
    }
    const LauncherSetup setup = SetUpLauncher(storage, launcherPlace, systemClock.Seconds());
    // Unchanged, the plugin has run since the console started; changed, only from the next start.
    launcherRuns = setup == LauncherSetup::Unchanged;
    return setup == LauncherSetup::Changed;
}

/**
 * Finds the logged-in user, does what the XMB's row asked for and lists the saves in the cloud for
 * the XMB anew. Started from its own icon, it only lists them, or signs the user in first.
 * @param consoleStorage the console's hard disk
 * @param requested what the XMB's row asked for (TakeXmbAction()); empty when started from the
 *        icon
 */
void runActionAndLists(ConsoleStorage &consoleStorage, const std::string &requested)
{
    if (!networkStart.Connect())
    {
        stopWith("Cloud Save Utility needs a network connection.");
        return;
    }
    ClientCredentials client = LoadUserCredentials(USER_CLIENT_FILE, "google");
    if (!client.IsComplete())
    {
        client = FetchPublishedCredentials(http, "google");
    }
    if (!client.IsComplete())
    {
        stopWith("Cannot reach the Cloud Save Utility configuration. Check the network.");
        return;
    }
    googleAuth.SetClient(client);

    const std::optional<std::string> user = FindLoggedInUser();
    if (!user)
    {
        stopWith(unknownUserMessage);
        return;
    }
    const std::string work = MakeUserDirectory(consoleStorage, WORK_DIR, *user);
    const std::string savedata = SavedataDirectory(*user);
    const XmbPlace userPlace = MakeXmbPlace(savedata + "/" CSU_USER_SAVE_FOLDER "/");
    CleanUpSaveWrites(consoleStorage, savedata, work);
    // Saves of another user or console are made this user's as they are downloaded.
    const std::optional<SaveTarget> target = ReadSaveTarget(*user);
    const SaveTarget *saveTarget = target ? &*target : nullptr;
    // A save that is missing, broken or not read holds no sign-in: the user is signed out for this
    // run, and a save not read takes no write (UserSave::Load()).
    ConsoleSaveStore saveStore;
    UserSave save(saveStore);
    save.Load();
    Config config;
    LoadConfig(save, config);
    // The first request finds the access token missing and gets one with this.
    googleAuth.SetRefreshToken(config.refreshToken);

    if (!InstallXmbFolder(consoleStorage, signedOutPlace))
    {
        syncDialog.ShowError("Cloud Save Utility cannot put its folder in the XMB.");
    }
    // Signed out, the lists need nothing from the cloud; written now, they are this app's even
    // when the user quits at the sign-in, as after an update.
    const bool startedSignedOut = config.refreshToken.empty();
    if (startedSignedOut)
    {
        refreshXmb(consoleStorage, save, userPlace, work, savedata, saveTarget, false,
                   RunListing());
    }
    // Without a sign-in the XMB has nothing to list.
    const std::string action =
        requested.empty() && config.refreshToken.empty() ? std::string(xmbSignIn) : requested;
    RunListing listing;
    if (!action.empty())
    {
        tell(consoleStorage, runXmbAction(consoleStorage, save, work, savedata, saveTarget, config,
                                          action, listing));
    }
    // A quit from the XMB leaves the lists as they are: the system may end the app any time.
    if (exitapp != 0)
    {
        return;
    }
    // Still signed out, the lists written at the start are the ones.
    if (!listing.listsCurrent && (!startedSignedOut || !config.refreshToken.empty()))
    {
        // The back button takes the message away; the lists are written all the same. A save's
        // row has shown it already.
        if (!listing.gamesKnown)
        {
            syncDialog.ShowWaiting("Updating the list...");
        }
        refreshXmb(consoleStorage, save, userPlace, work, savedata, saveTarget,
                   !config.refreshToken.empty(), listing);
        syncDialog.Close();
    }
    if (saveTarget == nullptr)
    {
        tell(consoleStorage, Result(targetUnknownMessage));
    }
    syncDialog.Close();
}

/**
 * Asks the launcher that runs to tear down, with the request it takes (CSU_UNINSTALL_REQUEST).
 * @param storage the console's hard disk
 */
void AskLauncherToTearDown(LocalStorage &storage)
{
    if (!storage.Write(CSU_UNINSTALL_REQUEST, ""))
    {
        debugPrintf("AskLauncherToTearDown: the launcher cannot be asked\n");
    }
}

/**
 * Takes off the console what neither deleting the app nor the Game Data Utility takes, once the
 * user agreed: the app's lines in the system's files and the requests in CSU_TMP_DIRECTORY. The
 * folder in the Game column goes first, as it alone is on the flash: when it stays, nothing else
 * goes, and the user is told. Then the launcher's line in the boot list goes, and the launcher that
 * runs is asked to tear down (AskLauncherToTearDown()). Every step can be done again after one that
 * stopped (UninstallXmbFolder(), RemoveLauncher(), RemoveFilesNamed()). The XMB's open lists stay
 * open: closing them is explore_plugin's command, in the VSH, which the app cannot call. The
 * restart is offered only once the launcher let go of its states (AwaitLauncherTeardown()). The
 * app's game data stays, for a reinstall, until the user deletes it in the Game Data Utility.
 * @param storage the console's disks, the flash among them
 */
void runUninstall(ConsoleStorage &storage)
{
    if (syncDialog.Ask(uninstallQuestion) != Answer::Yes)
    {
        return;
    }
    if (!UninstallXmbFolder(storage))
    {
        // Told as the system tells a delete that went wrong.
        syncDialog.ShowError(xmbDeleteError);
        return;
    }
    // Without Cobra or the launcher in place no launcher runs that would delete its states.
    const bool launcherLoaded = CobraRuns() && LauncherInPlace(storage, launcherPlace);
    if (launcherLoaded)
    {
        AskLauncherToTearDown(storage);
    }
    const std::vector<std::string> kept =
        launcherLoaded ? launcherFiles : std::vector<std::string>();
    bool removed = RemoveLauncher(storage, launcherPlace);
    removed = RemoveFilesNamed(storage, CSU_TMP_DIRECTORY, CSU_TMP_PREFIX, kept) && removed;
    debugPrintf("runUninstall: %s\n", removed ? "done" : "NOT all removed");
    if (launcherLoaded)
    {
        syncDialog.ShowWaiting(teardownWaiting);
    }
    const u64 waitStart = sysGetSystemTime();
    const LauncherTeardown teardown =
        AwaitLauncherTeardown(storage, launcherLoaded, launcherStates,
                              launcherTeardownPollMicroseconds, launcherTeardownWaitMicroseconds,
                              [](unsigned int microseconds) { sysUsleep(microseconds); });
    debugPrintf("runUninstall: launcher %s after %llu ms\n",
                teardown == LauncherTeardown::TornDown   ? "torn down"
                : teardown == LauncherTeardown::TimedOut ? "timed out, the app deleted its states"
                                                         : "not running",
                static_cast<unsigned long long>((sysGetSystemTime() - waitStart) / 1000));
    // A launcher in place need not run, as before the restart that loads it; then nothing took the
    // request.
    storage.Remove(CSU_UNINSTALL_REQUEST);
    if (launcherLoaded)
    {
        syncDialog.Close();
    }
    if (!removed)
    {
        syncDialog.ShowError(xmbDeleteError);
    }
    // The Game column the system shows comes from its file as the console started.
    if (exitapp == 0 && syncDialog.Ask(restartQuestion) == Answer::Yes)
    {
        RestartConsole();
    }
}

/**
 * The app on its own thread: takes the action the XMB's row left. An uninstall is done on its own,
 * without putting anything in place first. Otherwise it opens its game data, sees that the rows'
 * launcher plugin is in place, does what the row asked for and lists the saves for the XMB, then
 * goes back to the XMB. When the plugin changed, it offers to restart the console once the lists
 * are written, so that one start after an update is enough: the restart loads the plugin, and the
 * lists are this version's already.
 */
void runApp()
{
    // An ask a run cut short left would give another dialog "Cancel".
    cancelHint.Withdraw();
    ConsoleStorage consoleStorage;
    const std::string action = TakeXmbAction(consoleStorage, signedOutPlace);
    // Without its game data the app has nowhere to keep what it makes, the rows' scripts and the
    // uninstall's copies of the system's files among it; the row's action taken already is lost
    // then, as the user is told the app cannot go on. Deleted in the Game Data Utility, it is made
    // again here.
    if (!OpenGameData(consoleStorage))
    {
        stopWith(localFileMessage);
        exitapp = 1;
        return;
    }
    if (action == xmbUninstall)
    {
        runUninstall(consoleStorage);
        syncDialog.Close();
        exitapp = 1;
        return;
    }
    // They need no network or user, so a run that stops early does them too.
    MakeFolderIcons(consoleStorage, systemFolderRco, systemFolderTexture, folderIcons,
                    ZlibCompress);
    const bool launcherChanged = setUpLauncher(consoleStorage);
    if (exitapp == 0)
    {
        runActionAndLists(consoleStorage, action);
    }
    // A quit from the XMB ends the app without a question: the system may end it any time.
    if (launcherChanged && exitapp == 0 &&
        syncDialog.Ask(std::string(launcherSetUp) + restartQuestion) == Answer::Yes)
    {
        RestartConsole();
    }
    syncDialog.Close();
    exitapp = 1;
}

// The app's work needs more than a small thread's stack.
const u64 appThreadStackSize = 256 * 1024;
// Below the main thread's, which keeps the frames and the system's dialogs going.
const s32 appThreadPriority = 1500;
// How long the main thread waits between the system's callbacks when it has no frames to flip.
const unsigned int frameMicroseconds = 16667;

/** Runs the app on a thread of its own; see runApp. */
void runAppThread(void *)
{
    runApp();
    sysThreadExit(0);
}

int main(int argc, char **argv)
{
    netInitialize();
    debugInit();
    networkStart.Start();

    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, sysevent_callback, NULL);
    {
        // Without frames the system's dialogs do not show, but the app still does its work.
        BlankScreen blankScreen;
        const bool shown = blankScreen.Open();
        sys_ppu_thread_t appThread;
        const s32 created =
            sysThreadCreate(&appThread, runAppThread, nullptr, appThreadPriority,
                            appThreadStackSize, THREAD_JOINABLE, const_cast<char *>("app"));
        if (created != 0)
        {
            debugPrintf("The app thread cannot start: %08x\n", static_cast<unsigned int>(created));
            exitapp = 1;
        }

        while (exitapp == 0)
        {
            sysUtilCheckCallback();
            if (shown)
            {
                blankScreen.Flip();
            }
            else
            {
                sysUsleep(frameMicroseconds);
            }
        }

        debugPrintf("The application exited...%d\n", exitapp.load());

        // Joined before the screen goes and the dialog is closed, so the app's thread cannot open
        // one after; its waits for the user end once the app is closing.
        if (created == 0)
        {
            u64 status;
            sysThreadJoin(appThread, &status);
        }
        syncDialog.Close();
    }

    networkStart.Stop();
    debugClose();
    netDeinitialize();

    return 0;
}
