// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

#include <functional>
#include <string>
#include <vector>

/**
 * Deletes the files of a folder, as the requests and states the app and its plugins leave each
 * other in CSU_TMP_DIR, but those to keep.
 * @param storage the console's hard disk
 * @param directory the folder, without a slash at its end
 * @param kept the files that stay, by their paths, such as the states the running plugins still
 *        need
 * @return false when one of those to delete is still there
 */
bool RemoveFilesExcept(LocalStorage &storage, const std::string &directory,
                       const std::vector<std::string> &kept);

/**
 * Finishes what copies to USB devices left on every USB device mounted, and removes the devices'
 * work folders (CleanUpDeviceSaveWrites()), so that no device keeps anything of the app's.
 * @param storage the console's disks
 * @return false when a device's work folder is still there
 */
bool CleanUpUsbSaveWrites(LocalStorage &storage);

/** How the uninstall's wait for the running launcher's teardown ended. */
enum class LauncherTeardown
{
    /** No launcher runs: the uninstall's sweep took its states. */
    NoLauncher,
    /** The launcher tore down and deleted its states. */
    TornDown,
    /** It did not in time: the app deleted them. */
    TimedOut,
};

/**
 * Waits until the launcher that runs has torn down after the uninstall asked it to
 * (CSU_UNINSTALL_REQUEST): deleting its states is the last it does but taking CSU_TMP_DIR away
 * (launcher.c). A restart before that would cut the teardown short and leave them. When the
 * teardown has not ended in time, the app deletes them itself: a handler of the launcher's still
 * pending then misses its state, and the teardown waits on until the restart, which follows. A file
 * whose status cannot be read counts as gone.
 * @param storage the console's hard disk
 * @param running whether a launcher runs
 * @param states the launcher's states, by their paths
 * @param pollMicroseconds how often it looks
 * @param timeoutMicroseconds how long it waits at most
 * @param sleep waits the given microseconds
 * @return how the wait ended
 */
LauncherTeardown AwaitLauncherTeardown(LocalStorage &storage, bool running,
                                       const std::vector<std::string> &states,
                                       unsigned int pollMicroseconds,
                                       unsigned int timeoutMicroseconds,
                                       const std::function<void(unsigned int)> &sleep);
