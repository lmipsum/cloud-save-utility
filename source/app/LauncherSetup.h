// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

#include <string>

/** Where the XMB's launcher plugin comes from and where Cobra loads it from. */
struct LauncherPlace
{
    /** The plugin as the app's package brings it. */
    std::string bundled;
    /** Where Cobra loads it from, as its line in the boot list names it. */
    std::string installed;
    /** Cobra's list of the plugins it loads as the console starts. */
    std::string bootList;
    /** A copy of the boot list as it was before the app first added to it. */
    std::string bootListBackup;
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
 * Takes the launcher plugin out again: its line out of the boot list, written as ReplaceSafely()
 * writes, a list it was the only line of deleted; then the plugin's file, only once Cobra no
 * longer names it, and the plugin's folder when nothing else is in it. The copy of the boot list
 * SetUpLauncher() kept stays with the app. Done again, it finds nothing more to do.
 * @param storage the console's hard disk
 * @param place where the plugin and the boot list are
 * @return false when the line, the list left empty or the file is still there
 */
bool RemoveLauncher(LocalStorage &storage, const LauncherPlace &place);

/**
 * Whether the launcher plugin is in place for Cobra to load as the console starts: its file is
 * installed and the boot list names it.
 * @param storage the console's hard disk
 * @param place where the plugin and the boot list are
 */
bool LauncherInPlace(const LocalStorage &storage, const LauncherPlace &place);

/**
 * Puts the launcher plugin in place, so the XMB's rows can start the app. The plugin is copied
 * when the installed one differs from the app's, as after an update; its line is added to the boot
 * list when it lacks it, the old list kept as the backup unless one is kept already.
 * @param storage the console's hard disk
 * @param place where the plugin and the boot list are
 * @return whether it changed, and so runs only from the next start
 */
LauncherSetup SetUpLauncher(LocalStorage &storage, const LauncherPlace &place);
