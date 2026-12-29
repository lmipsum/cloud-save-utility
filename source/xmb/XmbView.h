// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The views the XMB lists the saves in the cloud in, and how the list files that hold each view are
 * named. The launcher plugin switches views by these names alone
 * (plugin/launcher/source/list_files.h, plugin/launcher/source/list_switch.h), so their rule is
 * kept apart from what the files hold.
 */
#pragma once

#include "csu_paths.h"

#include <string>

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
    /** A folder per game, by the game's title. */
    ByTitle,
    /** Every save in one list. */
    All,
};

/** How the XMB lists the saves in the cloud, as the user chose it on the XMB. */
struct XmbView
{
    XmbSort sort;
    XmbGroup group;
};

/**
 * Every sort and every group, in the order of their letters: a view's letters, as the launcher
 * plugin writes them, are at its sort's and group's place in these.
 */
const XmbSort xmbSorts[] = {XmbSort::DateNewest, XmbSort::Title};
const XmbGroup xmbGroups[] = {XmbGroup::ByTitle, XmbGroup::All};

/**
 * Reads the view the launcher plugin keeps (XmbPlace::viewFile): two letters, the sort's
 * (d newest first, t title) and the group's (t by title, a all).
 * @param text the file's content; a line end after the letters is allowed
 * @return the view; newest first in a folder per game when the text is not two letters, as
 *         before the user chose one. A letter that is none of its kind's, as of a sort no longer
 *         offered, gives way to that default, and the other letter is kept.
 */
XmbView ParseXmbView(const std::string &text);

/**
 * The list files' names in XmbPlace::directory. Each level of folders is a file of its own, as
 * the XMB opens a folder only from a file other than the one that lists it. These hold the view
 * the user chose last, which the XMB opens after the console starts.
 */
const char xmbMenuFile[] = CSU_MENU_LIST_FILE;
const char xmbSavesFile[] = CSU_SAVES_LIST_FILE;
const char xmbGamesFile[] = CSU_GAMES_LIST_FILE;

/**
 * The list file of the menu, which opens the saves in the cloud in a view, named as long as
 * xmbMenuFile: the launcher plugin switches views by changing the name in the XMB's stored address,
 * and the XMB keeps each file it read by its name, so each view needs a file of its own
 * (plugin/launcher/source/list_switch.h). The view's letters are in capitals, as the save API names
 * a save's files.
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

// The saves to choose several from, which only the save menu's selection page opens, in the
// system's list dialog, are in files of their own: a file a sort, with a view of all saves and one
// of each game's (XmbSelectFile, XmbSelectView). Their rows are of the Saved Data Utility's own
// class, for the wide row with the save's subtitle. On the XMB itself that class would open the
// system's own options menu for a save that is not the console's, so no other file may list it.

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
