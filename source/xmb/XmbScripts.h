// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The scripts the XMB's rows start, and the actions they leave for the app: the XMB cannot start
 * the app by itself, so a row runs a script that writes its action and asks the launcher plugin to
 * start the app. The lists name the scripts, the app writes them and reads back their actions, so
 * their names and actions are kept in one place.
 */
#pragma once

#include "xmb/XmbPlace.h"

#include "csu_paths.h"

#include <string>
#include <vector>

/**
 * What a row of the XMB starts: a script in webMAN MOD's language that writes the row's action to
 * the action file and asks the launcher plugin to start the app. The app's proxy runs it the way
 * webMAN does; webMAN runs scripts in its user mode, where its web commands write no files.
 */
struct XmbScript
{
    /** The row's key, which names the script. */
    std::string key;
    /** The action, as the action file holds it. */
    std::string action;
};

/** How a row's script is named in XmbPlace::scriptDirectory, after the row's key. */
const char xmbScriptSuffix[] = CSU_SCRIPT_SUFFIX;

/**
 * @name What a row asks the app to do, as the action file holds it
 * @{
 */
const char xmbSync[] = "sync";
const char xmbSignIn[] = "signin";
const char xmbSignOut[] = "signout";
/**
 * Takes the app's part of the system off the console: its folder in the Game column, its lists and
 * its launcher plugin; the user then deletes the app, and its game data in the Game Data Utility.
 */
const char xmbUninstall[] = "uninstall";
/** @} */

/**
 * @name The rows that act, by their keys and the actions their scripts leave
 * @{
 */
extern const XmbScript xmbSignInScript;
extern const XmbScript xmbSyncScript;
extern const XmbScript xmbSignOutScript;
extern const XmbScript xmbUninstallScript;
/** @} */

/**
 * The rows' scripts, by their names in XmbPlace::scriptDirectory, with the action each leaves:
 * every set of lists, signed in or not, of any user, starts its rows by these.
 */
std::vector<XmbScript> XmbScripts();

/**
 * A row's script.
 * @param place where the action file and the launch request are
 * @param script the row's script
 * @return the script: it writes the row's action to the action file anew, so that the file is as
 *         old as the row's choice, then the launch request
 */
std::string XmbScriptText(const XmbPlace &place, const XmbScript &script);
