// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/LauncherLink.h"

#include "app/AppPaths.h"
#include "console/Cobra.h"

#include "csu_paths.h"

#include <sys/systime.h>

namespace
{
/** How long the launcher plugin takes at most to take a notification: two of its polls. */
const unsigned int notificationWaitMicroseconds = 700000;
} // namespace

const LauncherPlace launcherPlace{CSU_LAUNCHER_BUNDLED, "/dev_hdd0/boot_plugins.txt",
                                  CSU_BACKUP_DIR, CSU_LAUNCHER_LOADED};

bool PutLauncherInPlace(const AppServices &services, ConsoleStorage &storage)
{
    if (!CobraRuns())
    {
        FileStatus told;
        if (!storage.Status(CSU_COBRA_NOTICE_FILE, told))
        {
            services.dialog.ShowInfo("The XMB rows of Cloud Save Utility need a CFW with Cobra.");
            storage.Write(CSU_COBRA_NOTICE_FILE, "");
        }
        return false;
    }
    const LauncherSetup setup = SetUpLauncher(storage, launcherPlace, services.clock.Seconds());
    // Unchanged, the plugin has run since the console started; changed, only from the next start.
    services.launcher.runs = setup == LauncherSetup::Unchanged;
    return setup == LauncherSetup::Changed;
}

void Tell(const AppServices &services, ConsoleStorage &storage, const Notice &notice)
{
    if (notice.text.empty())
    {
        return;
    }
    if (!notice.problem && services.launcher.runs &&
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
        services.launcher.runs = false;
    }
    services.dialog.ShowInfo(notice.text);
}
