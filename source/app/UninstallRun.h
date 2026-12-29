// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The uninstall row's run, which puts the steps of Uninstall.h in the order that leaves the console
 * as usable after each step as before it, and asks the user before the first and before the
 * restart.
 */
#pragma once

#include "app/AppServices.h"
#include "console/ConsoleStorage.h"

/**
 * Takes off the console what neither deleting the app nor the Game Data Utility takes, once the
 * user agreed: the app's lines in the system's files and CSU_TMP_DIR with its requests. The
 * folder in the Game column goes first, as it alone is on the flash: when it stays, nothing else
 * goes, and the user is told. Then the launcher's line in the boot list goes, and the launcher that
 * runs is asked to tear down. On every USB device mounted, a save a copy left aside goes back
 * first, then the device's work folder goes (CleanUpUsbSaveWrites()). Every step can be done again
 * after one that stopped (UninstallXmbFolder(), RemoveLauncher(), CleanUpUsbSaveWrites(),
 * RemoveFilesExcept(), RemoveTmpFolder()). The XMB's open lists stay open: closing them is
 * explore_plugin's command, in the VSH, which the app cannot call.
 * The folder goes, and the restart is offered, only once the launcher let go of its states
 * (AwaitLauncherTeardown()). The app's game data stays, for a reinstall, until the user deletes it
 * in the Game Data Utility.
 * @param services the run's services
 * @param storage the console's disks, the flash among them
 */
void RunUninstall(const AppServices &services, ConsoleStorage &storage);
