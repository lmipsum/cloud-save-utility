// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/XmbLists.h"
#include "sync/LocalStorage.h"

#include <string>

/**
 * Puts the Cloud Save Utility folder in the XMB's Game column, as webMAN MOD's installer puts its
 * own: the system's category_game.xml gets the app's line, written through the flash mounted
 * writable. Only a file whose edit is the file plus exactly that line is written
 * (InsertXmbCategoryEntry()), with every check and the copy EditCategoryFile() makes. A file that
 * has the line already, as after every run but the first and until a system update, is left alone.
 * @param storage the console's disks, the flash among them
 * @param place where the lists are
 * @return false when the line is not in the file and could not be written
 */
bool InstallXmbFolder(LocalStorage &storage, const XmbPlace &place);

/**
 * Takes the Cloud Save Utility folder out of the XMB's Game column again: exactly the lines the app
 * put in category_game.xml (RemoveXmbCategoryEntries()), written as InstallXmbFolder() writes. A
 * file without them is not written at all, nor the flash opened; one that is not as the app knows
 * it is left alone.
 * @param storage the console's disks, the flash among them
 * @return false when the app's lines are still in the file
 */
bool UninstallXmbFolder(LocalStorage &storage);

/**
 * Writes the XMB's lists in the order they come, and the rows' scripts in place of those of the
 * last lists.
 * @param storage the console's hard disk
 * @param place where the lists go
 * @param lists the files' content
 * @return false when one could not be written
 */
bool WriteXmbLists(LocalStorage &storage, const XmbPlace &place, const XmbLists &lists);

/**
 * Takes the action a row of the XMB left for the app, so it is done once. An action left long ago,
 * when a row's script wrote it but the app did not start, is dropped rather than done on a later
 * start.
 * @param storage the console's hard disk
 * @param place where the action file is
 * @return the action; empty when the app was started otherwise
 */
std::string TakeXmbAction(LocalStorage &storage, const XmbPlace &place);
