// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

#include <ctime>
#include <string>

/** Where the XMB's launcher plugin is and what the app keeps of it. */
struct LauncherPlace
{
    /**
     * The plugin as the app's package brings it, where Cobra loads it from, as its line in the
     * boot list names it: deleting the app takes it along.
     */
    std::string bundled;
    /** Cobra's list of the plugins it loads as the console starts. */
    std::string bootList;
    /**
     * Where the copies of the boot list go, as it was each time before the app added its line
     * (KeepCopy()).
     */
    std::string backupDirectory;
    /** Which plugin file runs, as the launcher noted it as it started (LauncherStamp()). */
    std::string loadedFile;
};

/** What setting up the launcher came to. */
enum class LauncherSetup
{
    /** It was in place: what runs is what the app brings. */
    Unchanged,
    /** It was put in place, and runs from the console's next start. */
    Changed,
    /** It could not be put in place. */
    Failed
};

/**
 * A file's stamp, as the launcher notes the file it was loaded from (launcher_loaded_stamp.h): the
 * low words of its size and of its change time, in hex.
 */
std::string LauncherStamp(const FileStatus &status);

/**
 * A boot list with a plugin's line added at its end, unless it has the line; every other line,
 * webMAN MOD's among them, stays as it is.
 * @param list the boot list; empty when there is none
 * @param path the plugin's path
 * @return the list with the line
 */
std::string WithBootLine(const std::string &list, const std::string &path);

/**
 * A boot list without a plugin's line: every other line stays as it is, with its own line end.
 * @param list the boot list
 * @param path the plugin's path; every line that names it, as Cobra reads lines, goes
 * @return the list without it; empty when it was the only line
 */
std::string WithoutBootLine(const std::string &list, const std::string &path);

/**
 * Takes the launcher plugin's line out of the boot list again, written as ReplaceSafely() writes,
 * a list it was the only line of deleted. The plugin's file goes with the app. Done again, it finds
 * nothing more to do.
 * @param storage the console's hard disk
 * @param place where the plugin and the boot list are
 * @return false when the line or the list left empty is still there
 */
bool RemoveLauncher(LocalStorage &storage, const LauncherPlace &place);

/**
 * Whether the launcher plugin is in place for Cobra to load as the console starts: its file is
 * there and the boot list names it.
 * @param storage the console's hard disk
 * @param place where the plugin and the boot list are
 */
bool LauncherInPlace(const LocalStorage &storage, const LauncherPlace &place);

/**
 * Puts the launcher plugin in place, so the XMB's rows can start the app: its line is added to the
 * boot list when it lacks it, a copy of the old list kept first. The plugin changed when its line
 * was added, or when no launcher noted this file as the one that runs, as after an update.
 * @param storage the console's hard disk
 * @param place where the plugin and the boot list are
 * @param now the time, which names the copy
 * @return whether it changed, and so runs only from the next start
 */
LauncherSetup SetUpLauncher(LocalStorage &storage, const LauncherPlace &place, std::time_t now);
