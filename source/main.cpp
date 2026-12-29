// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Playstation 3 Cloud Drive
 * Copyright (C) 2013-2014 Mohammad Haseeb aka MHAQS
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include <cstdio>
#include <string.h>

#include <stdio.h>
#include <stdlib.h>

#include <lv2/thread.h>
#include <sys/systime.h>
#include <sys/file.h>
#include <sys/thread.h>

#include <sysutil/sysutil.h>

#include <net/net.h>
#include <net/netctl.h>
#include <atomic>
#include <optional>
#include <string>
#include <vector>

#include "app/AppPaths.h"
#include "app/AppServices.h"
#include "app/Config.h"
#include "app/LauncherLink.h"
#include "app/ListsFolder.h"
#include "app/Messages.h"
#include "app/SyncRun.h"
#include "app/TmpFolder.h"
#include "app/UninstallRun.h"
#include "app/UserRun.h"
#include "app/XmbRun.h"
#include "auth/ClientCredentials.h"
#include "auth/GoogleDeviceAuth.h"
#include "auth/PublishedClient.h"
#include "console/Cobra.h"
#include "console/ConsoleIdentity.h"
#include "console/ConsoleSaveStore.h"
#include "console/ConsoleStorage.h"
#include "console/GameData.h"
#include "console/NetworkStart.h"
#include "console/Profile.h"
#include "console/SystemClock.h"
#include "drive/GoogleDrive.h"
#include "image/ZlibCompress.h"
#include "launcher/CancelHintRequest.h"
#include "log/DebugLog.h"
#include "net/HttpClient.h"
#include "sync/SaveArchives.h"
#include "sync/SaveScanner.h"
#include "sync/UserSave.h"
#include "ui/BlankScreen.h"
#include "ui/SyncDialog.h"
#include "ui/TransferBar.h"
#include "xmb/FolderIcons.h"
#include "xmb/XmbInstall.h"
#include "xmb/XmbScripts.h"
#include "xmb/XmbWrite.h"

#include "csu_paths.h"

/**
 * Uploads that run at once; Drive takes about a second to answer each, and these waits
 * overlap. Eight went 1.5 times as fast as four, with no request refused.
 */
const unsigned int parallelUploads = 8;

HttpClient http;
GoogleDeviceAuth googleAuth(http);

/**
 * Fetches the published Google client file.
 * @param file receives it
 * @return false when it could not be fetched
 */
bool fetchPublishedClient(std::string &file)
{
    const long status = http.Get(publishedClientUrl, HttpClient::Headers(), file);
    if (!HttpClient::Succeeded(status))
    {
        debugPrintf("The published client could not be fetched: %ld\n", status);
        return false;
    }
    return true;
}

/** The hard disk the published client is kept on (PublishedClient). */
ConsoleStorage clientStorage;
PublishedClient publishedClient(clientStorage, CSU_PUBLISHED_CLIENT_FILE, "google",
                                fetchPublishedClient);

/** The app thread and the main thread both use this flag. */
std::atomic<int> exitapp(0);

const SystemClock systemClock;
NetworkStart networkStart(exitapp);

/**
 * The app's folder pictures on the system's own folder, as the XMB's group view draws a game's
 * folder with the game's icon on it: the Cloud Storage row's cloud pressed into it, the Game
 * column row's cut out of it.
 */
const char systemFolderRco[] = "/dev_flash/vsh/resource/explore_category_game.rco";
const char systemFolderTexture[] = "item_tex_plain_folder";
const std::vector<FolderIcon> folderIcons{
    {CSU_CLOUD_PICTURE, CSU_APP_DIR CSU_CLOUD_PICTURE_NAME, 178, 29, 41, 121, CloudLook::Pressed},
    {CSU_FOLDER_PICTURE, CSU_APP_DIR CSU_FOLDER_PICTURE_NAME, 128, 20, 29, 88, CloudLook::Cut}};
/** The dialog's hard disk, for its ask for "Cancel". */
ConsoleStorage dialogStorage;
CancelHintRequest cancelHint(dialogStorage, CSU_CANCEL_HINT_REQUEST);
SyncDialog syncDialog(exitapp, cancelHint);
GoogleDrive drive(http, googleAuth, parallelUploads, MakeTransferBar(syncDialog));
LauncherStatus launcherStatus;
/** What the run's parts work through, made of the objects above. */
const AppServices services{googleAuth, drive, syncDialog, systemClock, exitapp, launcherStatus};

/**
 * Takes the system's events: the network's, and the user's quit from the XMB, which ends the app.
 * @param status the event
 */
void onSystemEvent(u64 status, u64, void *)
{
    networkStart.OnSystemEvent(status);
    switch (status)
    {
    case SYSUTIL_EXIT_GAME:
        exitapp = 1;
        break;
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
 * Sees that the console is online and gives the sign-in its Google client: the user's own, else
 * the published one, kept from an earlier launch, and fetched anew when Google no longer knows it.
 * @return false when the run cannot reach Google, which the user was told
 */
bool reachGoogle()
{
    if (!networkStart.Connect())
    {
        stopWith("Cloud Save Utility needs a network connection.");
        return false;
    }
    // Until a dialog of its own comes, the user sees the run at work, not an empty screen.
    syncDialog.ShowPleaseWait();
    const ClientCredentials own = LoadUserCredentials(CSU_CLIENT_FILE, "google");
    if (own.IsComplete())
    {
        googleAuth.SetClient(own);
        return true;
    }
    const ClientCredentials client = publishedClient.Get();
    if (!client.IsComplete())
    {
        stopWith("Cannot reach the Cloud Save Utility configuration. Check the network.");
        return false;
    }
    googleAuth.SetClient(client,
                         [](ClientCredentials &renewed) { return publishedClient.Renew(renewed); });
    return true;
}

/**
 * Finds the logged-in user, does what the XMB's row asked for and lists the saves in the cloud for
 * the XMB anew. Started from its own icon, it only lists them, or signs the user in first. What
 * the run changes of the user's save is committed once, at its end, as each commit takes the
 * system seconds.
 * @param consoleStorage the console's hard disk
 * @param requested what the XMB's row asked for (TakeXmbAction()); empty when started from the
 *        icon
 * @param restartFollows whether the run ends in the question to restart the PS3
 * @return a sign-in's result held back for the restart question; empty when there is none
 */
std::string runActionAndLists(ConsoleStorage &consoleStorage, const std::string &requested,
                              bool restartFollows)
{
    const std::optional<std::string> user = FindLoggedInUser();
    if (!user)
    {
        stopWith(unknownUserMessage);
        return std::string();
    }
    // A save that is missing or broken holds no sign-in: the user is signed out for this run. One
    // that cannot be read may hold a sign-in that a write would lose, so the run stops before any.
    ConsoleSaveStore saveStore;
    UserSave save(saveStore);
    if (save.Load() == SaveLoad::Unknown)
    {
        stopWith(localFileMessage);
        return std::string();
    }
    Config config;
    LoadConfig(save, config);
    // Without a sign-in the XMB has nothing to list.
    const std::string action =
        requested.empty() && config.refreshToken.empty() ? std::string(xmbSignIn) : requested;
    // A sign-out needs neither the network nor the Google client, so it is done offline too.
    if (action != xmbSignOut && !reachGoogle())
    {
        return std::string();
    }
    syncDialog.ShowPleaseWait();
    const std::string work = MakeUserDirectory(consoleStorage, CSU_WORK_DIR, *user);
    const std::string savedata = SavedataDirectory(*user);
    const XmbPlace userPlace = MakeXmbPlace(savedata + "/" CSU_USER_SAVE_FOLDER "/");
    CleanUpSaveWrites(consoleStorage, savedata, work);
    // Saves of another user or console are made this user's as they are downloaded.
    const std::optional<SaveTarget> target = ReadSaveTarget(*user);
    const UserRun run{consoleStorage, save, *user, work, savedata, target ? &*target : nullptr};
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
        RefreshXmb(services, run, userPlace, false, RunListing());
    }
    RunListing listing;
    std::string heldBack;
    if (!action.empty())
    {
        const Notice notice = RunXmbAction(services, run, config, action, listing);
        // A sign-in that went through is said in the restart question that ends the first run, so
        // the wait goes on to that one stop; a sign-in that did not go through stops it at once.
        if (restartFollows && action == xmbSignIn && !notice.problem)
        {
            heldBack = notice.text + " ";
        }
        else
        {
            Tell(services, consoleStorage, notice);
        }
    }
    // A quit from the XMB leaves the lists as they are: the system may end the app any time. What
    // the action staged is kept all the same.
    if (exitapp != 0)
    {
        if (!save.Commit())
        {
            debugPrintf("runActionAndLists: the user's save cannot be written at the quit\n");
        }
        return std::string();
    }
    // Still signed out, the lists written at the start are the ones.
    const bool refresh =
        !listing.listsCurrent && (!startedSignedOut || !config.refreshToken.empty());
    if (refresh)
    {
        // Shown already, it stays without a blink.
        syncDialog.ShowPleaseWait();
    }
    const bool kept =
        refresh ? RefreshXmb(services, run, userPlace, !config.refreshToken.empty(), listing)
                : save.Commit();
    if (!kept)
    {
        debugPrintf("runActionAndLists: the user's save cannot be written\n");
        Tell(services, consoleStorage, Problem(localFileMessage));
    }
    if (run.target == nullptr)
    {
        Tell(services, consoleStorage, Problem(targetUnknownMessage));
    }
    syncDialog.Close();
    return heldBack;
}

/**
 * The app on its own thread: takes the action the XMB's row left. An uninstall is done on its own,
 * with nothing put in place first but the folder of the requests (CSU_TMP_DIR). Otherwise it opens
 * its game data, sees that the rows' launcher plugin is in place, does what the row asked for and
 * lists the saves for the XMB, then goes back to the XMB. When the plugin changed, it offers to
 * restart the console once the lists are written, so that one start after an update is enough: the
 * restart loads the plugin, and the lists are this version's already.
 */
void runApp()
{
    ConsoleStorage consoleStorage;
    // The launcher made it only if it runs; without it no request of the app's reaches the
    // launcher, and the uninstall could not ask it to tear down. The row's action stays for the
    // next start.
    if (!MakeTmpFolder(consoleStorage))
    {
        stopWith(localFileMessage);
        exitapp = 1;
        return;
    }
    // An ask a run cut short left would give another dialog "Cancel".
    cancelHint.Withdraw();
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
        RunUninstall(services, consoleStorage);
        syncDialog.Close();
        exitapp = 1;
        return;
    }
    // They need no network or user, so a run that stops early does them too.
    RefreshFolderIcons(consoleStorage, systemFolderRco, systemFolderTexture, folderIcons,
                       ZlibCompress, FolderIconStamp{CSU_APP_PROGRAM, CSU_FOLDER_ICONS_STAMP});
    // The rows' scripts name the requests this version's launcher and proxy take; written before
    // anything that may stop the run, so an update's first run leaves no row without a way in.
    WriteXmbScripts(consoleStorage, signedOutPlace);
    const bool launcherChanged = PutLauncherInPlace(services, consoleStorage);
    std::string signInResult;
    if (exitapp == 0)
    {
        signInResult = runActionAndLists(consoleStorage, action, launcherChanged);
    }
    // A quit from the XMB ends the app without a question: the system may end it any time.
    if (launcherChanged && exitapp == 0 &&
        syncDialog.Ask(signInResult + launcherSetUp + restartQuestion) == Answer::Yes)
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

    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, onSystemEvent, NULL);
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
