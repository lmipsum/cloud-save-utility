// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/UninstallRun.h"

#include "app/LauncherLink.h"
#include "app/Messages.h"
#include "app/TmpFolder.h"
#include "app/Uninstall.h"
#include "console/Cobra.h"
#include "log/DebugLog.h"
#include "xmb/XmbInstall.h"
#include "xmb/XmbPick.h"

#include "csu_paths.h"

#include <string>
#include <vector>

#include <sys/systime.h>

namespace
{
/**
 * The states the launcher plugin keeps in CSU_TMP_DIR, which it deletes itself once the
 * uninstall's request came and it tore all down: while it runs, the uninstall leaves them, and
 * waits for that before it offers the restart, at most so long.
 */
const std::vector<std::string> launcherStates{CSU_LAUNCHER_STATE, CSU_PAD_STATE,
                                              CSU_LAUNCHER_LOADED};
/** What the launcher deletes as it tears down: its states and the uninstall's request. */
const std::vector<std::string> launcherFiles{CSU_LAUNCHER_STATE, CSU_PAD_STATE, CSU_LAUNCHER_LOADED,
                                             CSU_UNINSTALL_REQUEST};
const unsigned int launcherTeardownPollMicroseconds = 100000;
const unsigned int launcherTeardownWaitMicroseconds = 10 * microsecondsPerSecond;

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
} // namespace

void RunUninstall(const AppServices &services, ConsoleStorage &storage)
{
    SyncDialog &dialog = services.dialog;
    if (dialog.Ask(uninstallQuestion) != Answer::Yes)
    {
        return;
    }
    if (!UninstallXmbFolder(storage))
    {
        // Told as the system tells a delete that went wrong.
        dialog.ShowError(xmbDeleteError);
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
    removed = RemoveFilesExcept(storage, CSU_TMP_ROOT, kept) && removed;
    if (launcherLoaded)
    {
        dialog.ShowWaiting(teardownWaiting);
    }
    const u64 waitStart = sysGetSystemTime();
    const LauncherTeardown teardown =
        AwaitLauncherTeardown(storage, launcherLoaded, launcherStates,
                              launcherTeardownPollMicroseconds, launcherTeardownWaitMicroseconds,
                              [](unsigned int microseconds) { sysUsleep(microseconds); });
    debugPrintf("RunUninstall: launcher %s after %llu ms\n",
                teardown == LauncherTeardown::TornDown   ? "torn down"
                : teardown == LauncherTeardown::TimedOut ? "timed out, the app deleted its states"
                                                         : "not running",
                static_cast<unsigned long long>((sysGetSystemTime() - waitStart) / 1000));
    // Only now does no launcher keep a state in the folder. A launcher in place need not run, as
    // before the restart that loads it; then nothing took the request, which goes with the folder.
    removed = RemoveTmpFolder(storage) && removed;
    debugPrintf("RunUninstall: %s\n", removed ? "done" : "NOT all removed");
    if (launcherLoaded)
    {
        dialog.Close();
    }
    if (!removed)
    {
        dialog.ShowError(xmbDeleteError);
    }
    // The Game column the system shows comes from its file as the console started.
    if (services.closing == 0 && dialog.Ask(restartQuestion) == Answer::Yes)
    {
        RestartConsole();
    }
}
