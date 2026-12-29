// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

#include <ctime>
#include <string>

/**
 * Replaces a file the console needs, such as the Game column's file of the flash or Cobra's boot
 * list, so that it is never half written: the new content is written beside it and read back
 * before the old file is moved aside, and only two renames happen after that, the file missing
 * only between them; should the second fail, the old file is put back, by name or else by its
 * content. The new file and the old one keep names of the app's own beside it (path + ".csu.new",
 * path + ".csu.bak"), so a backup another tool keeps is left as it is.
 * @param storage the disk the file is on
 * @param path the file
 * @param content its new content
 * @return false when the old file is still in place or put back, or, should even that fail, the
 *         file is missing and both names of the app's beside it hold the old and the new content
 */
bool ReplaceSafely(LocalStorage &storage, const std::string &path, const std::string &content);

/**
 * Where ReplaceSafely() keeps the old file beside the new one, until RemoveReplaceLeftovers().
 * @param path the file
 */
std::string ReplacedFile(const std::string &path);

/**
 * Deletes what ReplaceSafely() leaves beside a file: the old file once the new one is in place, and
 * a new one a run cut short left. Only these two names of the app's own are touched.
 * @param storage the disk the file is on
 * @param path the file
 */
void RemoveReplaceLeftovers(LocalStorage &storage, const std::string &path);

/**
 * Keeps a copy of a file's content in a folder of its own, named after the file and the time, so
 * that the user can put it back by hand. A copy of the same name is never overwritten: the name
 * then gets a number.
 * @param storage the disk the folder is on
 * @param directory the folder, ending in a slash; made when missing
 * @param name the file's name
 * @param content the file's content
 * @param when the time, in UTC in the copy's name
 * @return the copy's path; empty when it could not be written and read back the same
 */
std::string KeepCopy(LocalStorage &storage, const std::string &directory, const std::string &name,
                     const std::string &content, std::time_t when);
