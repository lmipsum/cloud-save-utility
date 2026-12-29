// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What a set of the XMB's lists holds: the saves in the cloud as the XMB lists them, and the list
 * files made of them in every view, with the rows' index the launcher plugin reads. How the files
 * are named is XmbView.h's, and what the rows start is XmbScripts.h's.
 */
#pragma once

#include "sync/LocalStorage.h"
#include "sync/SaveBrowser.h"
#include "ui/CloudSaveText.h"
#include "xmb/XmbPlace.h"
#include "xmb/XmbView.h"

#include "csu_paths.h"

#include <string>
#include <vector>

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

/** A file of a set of lists in XmbPlace::directory. */
struct XmbFile
{
    std::string name;
    std::string content;
};

/**
 * The folder row's own list file in XmbPlace::sharedDirectory, which opens the menu of the
 * logged-in user's lists.
 */
const char xmbFolderFile[] = CSU_FOLDER_LIST_FILE;
/**
 * The rows' index in XmbPlace::directory, from which the launcher plugin tells what a focused row
 * is by its title and description, and shows what the row has no room for. A line per row, its
 * fields separated by tabs; a backslash, a tab and a line break in a field are written as "\\",
 * "\t" and "\n". The saves in the cloud's row comes first, when it is listed, then each game's
 * folder before its saves:
 *   C, key, (empty), (empty), description
 *   G, key, game ID, title, description, number of saves
 *   S, key, save folder's name, title, description, subtitle, stored, size, detail, game ID, icon
 * The title, the description and a save's icon are the row's own, so they match what the XMB
 * shows; the icon is its file's path, as the row's "icon" has it, or the system icon's name, as its
 * "icon_rsc" has it. The C row is found by its key.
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
 * @param freeSpace the Google storage's free space and size (ShownFreeSpace()), shown under the
 *        saves in the cloud and on their Information; empty when not known
 * @param games the games in the cloud by title, with their saves newest first
 * @param chosen the view the user chose last, which the files of the lists' own names hold
 * @param account the signed-in Google account as the sign-out row shows it under its title
 *        (ShownAccount()); empty for none
 * @return the files' content
 */
XmbLists MakeXmbLists(const XmbPlace &place, bool signedIn, bool rowsRun,
                      const std::string &freeSpace, const std::vector<XmbGame> &games,
                      const XmbView &chosen, const std::string &account = std::string());

/**
 * The folder row's own list file (xmbFolderFile), whose folder opens the menu of a set of lists.
 * @param place where the file's picture is
 * @param listsDirectory the set's folder: CSU_CURRENT_DIR, which Cobra maps to the logged-in
 *        user's lists or to the signed-out ones (MapCurrentLists() in console/Cobra.h), or one
 *        set's own without Cobra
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
