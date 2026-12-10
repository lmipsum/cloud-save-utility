// SPDX-License-Identifier: GPL-3.0-or-later
// Where a user's XMB lists of the app's are: in the user's save of the app's
// (CSU_USER_SAVE_FOLDER), in /dev_hdd0/home/<the user's 8 digits>/savedata/, which the app writes
// through the system's save API; their files are plain, for the XMB and the modules to read.

#ifndef CSU_USER_LISTS_H
#define CSU_USER_LISTS_H

#include <stddef.h>
#include <stdint.h>

#include "csu_paths.h"

// Room for a list folder's path and its NUL.
#define USER_LISTS_DIR_BYTES (CSU_LIST_DIR_LENGTH + 1)
// Room for the path of a list folder's row index (CSU_ROWS_FILE_NAME) and its NUL.
#define USER_LISTS_ROWS_PATH_BYTES (CSU_LIST_DIR_LENGTH + sizeof CSU_ROWS_FILE_NAME)

/**
 * A user's list folder, ending in a slash.
 * @param user the user's number, as the /dev_hdd0/home folder names it
 * @param directory receives it, NUL-ended; USER_LISTS_DIR_BYTES
 * @return 0 when the number is no user's, which has 1 to CSU_USER_DIGITS digits
 */
int user_lists_directory_of(int32_t user, char *directory);

/**
 * A file of the logged-in user's list folder, as the VSH's user settings tell the user.
 * @param name the file's name
 * @param path receives the file's path, NUL-ended
 * @param room the bytes path has
 * @return the path's length; 0 when no user is known or it does not fit
 */
size_t user_lists_path(const char *name, char *path, size_t room);

#endif
