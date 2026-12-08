// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/XmbLists.h"
#include "sync/LocalStorage.h"

#include <functional>
#include <string>
#include <vector>

/**
 * Deletes the XMB's lists of the app's naming (AppXmbFiles()), the rows' scripts with their folder
 * and a row's action not taken yet. Anything else in the lists' folder, such as webMAN MOD's own
 * lists, stays. Done again, it finds nothing more to do.
 * @param storage the console's hard disk
 * @param place where the lists, the scripts and the action file are
 * @return false when one of them is still there
 */
bool RemoveXmbLists(LocalStorage &storage, const XmbPlace &place);

/**
 * Deletes the files of a folder whose names start so, as the app and its plugins name the requests
 * and states they leave each other in CSU_TMP_DIRECTORY, but those to keep.
 * @param storage the console's hard disk
 * @param directory the folder, without a slash at its end
 * @param prefix how the names start
 * @param kept the files that stay, by their paths, such as the states the running plugins still
 *        need
 * @return false when one of those to delete is still there
 */
bool RemoveFilesNamed(LocalStorage &storage, const std::string &directory,
                      const std::string &prefix, const std::vector<std::string> &kept);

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
 * Waits until the launcher that runs has torn down after the uninstall removed its installed copy:
 * deleting its states is the last it does (launcher.c). A restart before that would cut the
 * teardown short and leave them. When the teardown has not ended in time, the app deletes them
 * itself: a handler of the launcher's still pending then misses its state, and the teardown waits
 * on until the restart, which follows. A file whose status cannot be read counts as gone.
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
