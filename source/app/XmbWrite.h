// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/UserSave.h"
#include "app/XmbLists.h"
#include "sync/LocalStorage.h"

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
 * files of the last lists these have not (StaleXmbFiles()), in one write of the save.
 * @param save the logged-in user's save, loaded
 * @param lists the files' content
 * @return false when the save could not be written
 */
bool WriteUserXmbLists(UserSave &save, const XmbLists &lists);

/**
 * Deletes every list file of the user's save (IsXmbListFile()), as the user signs out, so that the
 * launcher plugin points the folder row at the signed-out lists (plugin/launcher folder_owner.h).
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
 * Points the folder row's own list file at a set of lists (XmbFolderFile()): the logged-in user's
 * once they are written, the signed-out lists otherwise.
 * @param storage the console's hard disk
 * @param place the set the folder row opens
 * @return false when the file could not be written
 */
bool WriteXmbFolder(LocalStorage &storage, const XmbPlace &place);
