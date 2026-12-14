// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "console/WritableFlash.h"
#include "sync/LocalStorage.h"
#include "xmb/XmbCategory.h"

#include <ctime>
#include <functional>
#include <string>

/**
 * The XMB's Game column on the flash, after the flash's root: /dev_flash as the system reads it, or
 * a root that shows the flash writable (XMB_CATEGORY_GAME_XML in
 * https://github.com/aldostools/webMAN-MOD/blob/master/_Projects_/updater/source/main.c).
 */
const char categoryFileOnFlash[] = "/vsh/resource/explore/xmb/category_game.xml";

/**
 * Edits the Game column's file as the system has it now, and writes the edit to the flash when it
 * changes the file. The file must read whole, as its size says; the edit must say Changed
 * (XmbCategory.h); the writable root must show the very file the edit was made of; the flash must
 * have room. Only then a copy of the file as it was goes to the app's backups (CSU_BACKUP_DIR),
 * never overwriting one, and the file is replaced as ReplaceSafely() does, the app's
 * leftovers beside it deleted. An edit that changes nothing makes the flash neither opened nor
 * copied.
 * @param storage the console's disks, the flash among them
 * @param flash shows the flash writable
 * @param edit the edit of the file's content
 * @param now the time, which names the copy
 * @return false when the file could not be read, the edit refused it, or it could not be written
 */
bool EditCategoryFile(LocalStorage &storage, WritableFlash &flash,
                      const std::function<CategoryEdit(const std::string &)> &edit,
                      std::time_t now);
