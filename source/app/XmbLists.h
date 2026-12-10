// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/CloudSaveText.h"
#include "sync/LocalStorage.h"
#include "sync/SaveBrowser.h"

#include "csu_paths.h"

#include <string>
#include <vector>

/** Where the XMB finds a set of the app's lists, and how its rows start the app. */
struct XmbPlace
{
    /**
     * The folder of the set's list files, ending in a slash: the logged-in user's save, or the
     * signed-out lists in the game data (CSU_SIGNED_OUT_DIR), both CSU_LIST_DIR_LENGTH bytes.
     */
    std::string directory;
    /**
     * The folder of what every user shares, ending in a slash: the folder row's own list file
     * (XmbFolderFile()), and no ICON0.PNG.
     */
    std::string sharedDirectory;
    /** The folder of the rows' scripts, ending in a slash. */
    std::string scriptDirectory;
    /** The file a row's script writes its action to before it starts the app. */
    std::string actionFile;
    /** The file a row's script writes to have the launcher plugin start the app. */
    std::string launchRequest;
    /** The app's picture of the cloud, which its Cloud Storage row shows. */
    std::string cloudIcon;
    /** The app's picture of its folder, which its row in the Game column shows. */
    std::string folderIcon;
    /** The file the launcher plugin keeps the view in (ParseXmbView()). */
    std::string viewFile;
};

/** A save as the XMB lists it, like the Saved Data Utility. */
struct XmbSave
{
    /** The save folder's name, which a row's action names. */
    std::string name;
    /** The game's title. */
    std::string title;
    /** The save's subtitle; its folder's name when it has none. */
    std::string subtitle;
    /** The row's description: when the save was stored, two spaces, and its size. */
    std::string info;
    /** When the save was stored, as the console shows dates. */
    std::string updated;
    /** The save's size, as the console shows it. */
    std::string size;
    /** What the game says of the save, without the line breaks it may end with. */
    std::string detail;
    /** When the save was stored, as Drive gives it, which sorts as text does. */
    std::string modified;
    /** The game's ID. */
    std::string titleId;
    /** The save's own icon; empty when the console has none of it to show. */
    std::string icon;
    /** Whether the console has the cloud's copy. */
    bool downloaded;
};

/** A game as the XMB lists it: a folder of its saves. */
struct XmbGame
{
    /** The game's title. */
    std::string title;
    /** The game's ID. */
    std::string titleId;
    /** Its saves, the one stored last first. */
    std::vector<XmbSave> saves;
};

/** The order the XMB lists the saves in the cloud in. */
enum class XmbSort
{
    /** By the time the save was stored, the newest first. */
    DateNewest,
    /** By the game's title, then the save's subtitle. */
    Title,
};

/** Whether the XMB lists the saves in the cloud in a folder per game, or all in one list. */
enum class XmbGroup
{
    ByTitle,
    All,
};

/** How the XMB lists the saves in the cloud, as the user chose it on the XMB. */
struct XmbView
{
    XmbSort sort;
    XmbGroup group;
};

/**
 * Reads the view the launcher plugin keeps (XmbPlace::viewFile): two letters, the sort's
 * (d newest first, t title) and the group's (t by title, a all).
 * @param text the file's content; a line end after the letters is allowed
 * @return the view; newest first by title when the text is no two letters, as before the user
 *         chose one. A letter that is none of its kind's, as of a sort no longer offered, gives
 *         way to that default, and the other letter is kept.
 */
XmbView ParseXmbView(const std::string &text);

/**
 * The list file of the menu, which opens the saves in the cloud in a view, named as long as
 * xmbMenuFile: the launcher plugin switches views by changing the name in the XMB's stored address,
 * and the XMB keeps each file it read by its name, so each view needs a file of its own. The view's
 * letters are in capitals, as the save API names a save's files.
 * @return such as "M_DT.XML"
 */
std::string XmbMenuVariant(const XmbView &view);

/**
 * The list file of the saves in the cloud in a view, as long as xmbSavesFile.
 * @return such as "SA_DT.XML"
 */
std::string XmbSavesVariant(const XmbView &view);

/**
 * The list file of each game's saves in an order, as long as xmbGamesFile: only the saves in a
 * folder per game need it, so its group letter is always that one's, such as "GA_DT.XML".
 */
std::string XmbGamesVariant(XmbSort sort);

/**
 * The view that lists saves to choose several from, in a sort, which the sort's list file holds
 * (XmbSelectFile()).
 * @param titleId the game whose saves it lists; empty for the saves of every game
 * @return such as "csu_select_d", or "csu_select_d_BLES00001" for a game's
 */
std::string XmbSelectView(XmbSort sort, const std::string &titleId = std::string());

/**
 * The list file of the saves to choose several from in a sort: the view of all saves and every
 * game's view (XmbSelectView()).
 * @return such as "SELECT_D.XML"
 */
std::string XmbSelectFile(XmbSort sort);

/**
 * What a row of the XMB starts: a script in webMAN MOD's language that writes the row's action to
 * the action file and asks the launcher plugin to start the app. webMAN runs it, or the app's proxy
 * when webMAN does not run; webMAN runs scripts in its user mode, where its web commands write no
 * files.
 */
struct XmbScript
{
    /** The row's key, which names the script. */
    std::string key;
    /** The action, as the action file holds it. */
    std::string action;
};

/** A file of a set of lists in XmbPlace::directory. */
struct XmbFile
{
    std::string name;
    std::string content;
};

// How a row's script is named in XmbPlace::scriptDirectory, after the row's key.
const char xmbScriptSuffix[] = CSU_SCRIPT_SUFFIX;

// The folder row's own list file in XmbPlace::sharedDirectory, which opens the menu of the
// logged-in user's lists.
const char xmbFolderFile[] = CSU_FOLDER_LIST_FILE;
// The list files' names in XmbPlace::directory. Each level of folders is a file of its own, as
// the XMB opens a folder only from a file other than the one that lists it. These hold the view
// the user chose last, which the XMB opens after the console starts.
const char xmbMenuFile[] = CSU_MENU_LIST_FILE;
const char xmbSavesFile[] = CSU_SAVES_LIST_FILE;
const char xmbGamesFile[] = CSU_GAMES_LIST_FILE;
// The saves to choose several from, which only the save menu's selection page opens, in the
// system's list dialog, are in files of their own: a file a sort, with a view of all saves and one
// of each game's (XmbSelectFile, XmbSelectView). Their rows are of the Saved Data Utility's own
// class, for the wide row with the save's subtitle. On the XMB itself that class would open the
// system's own options menu for a save that is not the console's, so no other file may list it.

/**
 * The rows' index in XmbPlace::directory, from which the launcher plugin tells what a focused row
 * is by its title and description, and shows what the row has no room for. A line per row, its
 * fields separated by tabs; a backslash, a tab and a line break in a field are written as "\\",
 * "\t" and "\n". The saves in the cloud's row comes first, when it is listed, then each game's
 * folder before its saves:
 *   C, key, (empty), (empty), description
 *   G, key, game ID, title, description, number of saves
 *   S, key, save folder's name, title, description, subtitle, stored, size, detail, game ID
 * The title and the description are the row's own, so they match what the XMB shows; the C row is
 * found by its key.
 */
const char xmbRowsFile[] = CSU_ROWS_FILE_NAME;

/** A set of lists: the list files of XmbPlace::directory. */
struct XmbLists
{
    /**
     * Every file of the set: the lists of every view, the saves to choose several from, and the
     * rows' index.
     */
    std::vector<XmbFile> files;
};

/**
 * Whether a file of XmbPlace::directory is one a set of lists has, of any view: in the user's save,
 * every other file is the app's own.
 */
bool IsXmbListFile(const std::string &name);

/**
 * The files of older lists that these lists no longer have, such as a view of a sort the lists no
 * longer offer. Only names the lists make are ever counted.
 * @param present the files in XmbPlace::directory
 */
std::vector<std::string> StaleXmbFiles(const std::vector<std::string> &present,
                                       const XmbLists &lists);

// What a row asks the app to do, as the action file holds it.
const char xmbSync[] = "sync";
const char xmbSignIn[] = "signin";
const char xmbSignOut[] = "signout";
// Takes the app's part of the system off the console: its folder in the Game column, its lists and
// its launcher plugin; the user then deletes the app, and its game data in the Game Data Utility.
const char xmbUninstall[] = "uninstall";

/**
 * The rows' scripts, by their names in XmbPlace::scriptDirectory, with the action each leaves:
 * every set of lists, signed in or not, of any user, starts its rows by these.
 */
std::vector<XmbScript> XmbScripts();

/**
 * A set of the XMB's lists in every view. Each row that acts starts a script (XmbScripts()), which
 * leaves its action for the app and asks the launcher plugin to start it; the XMB cannot start the
 * app by itself. Without Cobra, which loads the launcher, the rows that act are left out. The saves
 * in the cloud and the Local Storage folder, the system's own Saved Data Utility, come before the
 * rows that act; a save's row starts nothing, as its options menu acts on it, and has the same key
 * in every view, so a view can change without the app.
 * @param place where the lists are, and how the app is started
 * @param signedIn whether the user is signed in; without it only the sign-in and uninstall rows
 *        are listed
 * @param rowsRun whether the rows' scripts can run: Cobra loads the launcher, which has webMAN MOD
 *        or the app's proxy run them
 * @param freeSpace the Google storage's free space and size (ShownFreeSpace), shown under the saves
 *        in the cloud and on their Information; empty when not known
 * @param games the games in the cloud by title, with their saves newest first
 * @param chosen the view the user chose last, which the files of the lists' own names hold
 * @param account the signed-in Google account as the sign-out row shows it under its title
 *        (ShownAccount); empty for none
 * @return the files' content
 */
XmbLists MakeXmbLists(const XmbPlace &place, bool signedIn, bool rowsRun,
                      const std::string &freeSpace, const std::vector<XmbGame> &games,
                      const XmbView &chosen, const std::string &account = std::string());

/**
 * A row's script.
 * @param place where the action file and the launch request are
 * @param script the row's script
 * @return the script: it writes the row's action to the action file anew, so that the file is as
 *         old as the row's choice, then the launch request
 */
std::string XmbScriptText(const XmbPlace &place, const XmbScript &script);

/**
 * The folder row's own list file (xmbFolderFile), whose folder opens the menu of a set of lists.
 * @param place where the file's picture is
 * @param listsDirectory the set's folder: CSU_CURRENT_DIR, which Cobra maps to the logged-in
 *                       user's lists or to the signed-out ones (MapCurrentLists()), or one set's
 *                       own without Cobra
 * @return the file's content
 */
std::string XmbFolderFile(const XmbPlace &place, const std::string &listsDirectory);

/**
 * The element of category_game.xml that puts the app's folder in the XMB's Game column
 * (InsertXmbCategoryEntry(), RemoveXmbCategoryEntries()).
 * @param place where the folder row's own list file is
 * @return the element, without its indentation
 */
std::string XmbCategoryEntry(const XmbPlace &place);

/**
 * The games in the cloud as the XMB lists them, with each game's saves, newest first. A save the
 * console has the cloud's copy of shows its own icon.
 * @param browser the saves in the cloud, listed already
 * @param storage the console's hard disk
 * @param savedata the user's savedata directory
 * @param style how the console shows dates
 * @return the games
 */
std::vector<XmbGame> XmbGames(SaveBrowser &browser, const LocalStorage &storage,
                              const std::string &savedata, const DateStyle &style);
