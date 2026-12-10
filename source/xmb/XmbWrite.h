// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"
#include "sync/UserSave.h"
#include "xmb/XmbLists.h"

/**
 * Writes a set of the XMB's lists into a folder of the game data, in the order they come, and
 * deletes the files of the last lists these have not (StaleXmbFiles()).
 * @param storage the console's hard disk
 * @param place where the lists go
 * @param lists the files' content
 * @return false when one could not be written
 */
bool WriteXmbLists(LocalStorage &storage, const XmbPlace &place, const XmbLists &lists);

/**
 * Writes a set of the XMB's lists into the user's save, in the order they come, and deletes the
 * files of the last lists these have not (StaleXmbFiles()), in one write of the save, which commits
 * every change staged in the save with them (UserSave::Commit()).
 * @param save the logged-in user's save, loaded
 * @param lists the files' content
 * @return false when the save could not be written
 */
bool WriteUserXmbLists(UserSave &save, const XmbLists &lists);

/**
 * Deletes every list file of the user's save (IsXmbListFile()), as the user signs out: the folder
 * row opens the signed-out lists from then on (OpenListsInFolder() in app/ListsFolder.h). The write
 * commits every change staged in the save with it (UserSave::Commit()).
 * @param save the logged-in user's save, loaded
 * @return false when the save could not be written
 */
bool RemoveUserXmbLists(UserSave &save);

/**
 * Writes the rows' scripts (XmbScripts()) and deletes every other file of the scripts' folder,
 * such as a script of a row no list has any more.
 * @param storage the console's hard disk
 * @param place where the scripts go
 * @return false when one could not be written
 */
bool WriteXmbScripts(LocalStorage &storage, const XmbPlace &place);

/**
 * Writes the folder row's own list file (XmbFolderFile()).
 * @param storage the console's hard disk
 * @param place where it goes
 * @param listsDirectory the folder of the lists its folder opens
 * @return false when the file could not be written
 */
bool WriteXmbFolder(LocalStorage &storage, const XmbPlace &place,
                    const std::string &listsDirectory);
