// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Where a user's XMB lists of the app's are: in the user's save of the app's
 * (CSU_USER_SAVE_FOLDER), in /dev_hdd0/home/<the user's 8 digits>/savedata/, which the app writes
 * through the system's save API; their files are plain, for the XMB and the modules to read.
 */

#ifndef CSU_USER_LISTS_H
#define CSU_USER_LISTS_H

#include <stddef.h>
#include <stdint.h>

#include "csu_paths.h"

/** Room for a list folder's path and its NUL. */
#define USER_LISTS_DIR_BYTES (CSU_LIST_FOLDER_LENGTH + 1)
/** Room for the path of a list folder's row index (CSU_ROWS_FILE_NAME) and its NUL. */
#define USER_LISTS_ROWS_PATH_BYTES (CSU_LIST_FOLDER_LENGTH + sizeof CSU_ROWS_FILE_NAME)

/**
 * A user's list folder, ending in a slash.
 * @param user the user's number, as the /dev_hdd0/home folder names it
 * @param directory receives it, NUL-ended; USER_LISTS_DIR_BYTES
 * @return 1 when written; 0, the directory empty, when the number is no user's (a user's number
 *         has 1 to CSU_USER_DIGITS digits)
 */
int user_lists_directory_of(int32_t user, char *directory);

/**
 * The logged-in user, as the VSH's user settings tell.
 * @return the user's number, as the /dev_hdd0/home folder names it; 0 when no user is logged in
 */
int32_t user_lists_current_user(void);

/**
 * A file of a user's list folder.
 * @param user the user's number, as the /dev_hdd0/home folder names it
 * @param name the file's name
 * @param path receives the file's path, NUL-ended
 * @param room the bytes path has
 * @return the path's length; 0 when the number is no user's or the path does not fit
 */
size_t user_lists_file_of(int32_t user, const char *name, char *path, size_t room);

/**
 * A file of the logged-in user's list folder (user_lists_current_user()).
 * @param name the file's name
 * @param path receives the file's path, NUL-ended
 * @param room the bytes path has
 * @return the path's length; 0 when no user is known or it does not fit
 */
size_t user_lists_path(const char *name, char *path, size_t room);

#endif
