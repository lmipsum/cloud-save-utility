// SPDX-License-Identifier: GPL-3.0-or-later
#include "user_lists.h"

#include "csu_text.h"
#include "sys_prx_for_user.h"
#include "xsetting.h"

/** The highest number a user's folder name holds. */
#define USER_NUMBER_MAX 99999999

_Static_assert(CSU_USER_DIGITS == 8, "USER_NUMBER_MAX has CSU_USER_DIGITS digits");

int user_lists_directory_of(int32_t user, char *directory)
{
    if (user < 1 || user > USER_NUMBER_MAX)
    {
        directory[0] = '\0';
        return 0;
    }
    size_t length = csu_text_append(directory, 0, USER_LISTS_DIR_BYTES, CSU_USER_HOME_DIR);
    length = csu_text_put_decimal(directory, length, USER_LISTS_DIR_BYTES, (uint32_t)user,
                                  CSU_USER_DIGITS);
    length = csu_text_append(directory, length, USER_LISTS_DIR_BYTES, CSU_USER_SAVE_IN_HOME);
    return length == CSU_LIST_FOLDER_LENGTH;
}

int32_t user_lists_current_user(void)
{
    return xsetting_users()->GetCurrentUserNumber();
}

size_t user_lists_file_of(int32_t user, const char *name, char *path, size_t room)
{
    char directory[USER_LISTS_DIR_BYTES];
    if (!user_lists_directory_of(user, directory))
    {
        return 0;
    }
    size_t length = csu_text_append(path, 0, room, directory);
    length = csu_text_append(path, length, room, name);
    return length == CSU_LIST_FOLDER_LENGTH + _sys_strlen(name) ? length : 0;
}

size_t user_lists_path(const char *name, char *path, size_t room)
{
    return user_lists_file_of(user_lists_current_user(), name, path, room);
}
