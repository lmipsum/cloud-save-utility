// SPDX-License-Identifier: GPL-3.0-or-later
// A save folder's name as the console gives one (CELL_SAVEDATA_DIRNAME_SIZE less its NUL), the one
// rule the app, the launcher and the save menu take a name by: capitals, digits, '-' and '_', 1
// to 31 of them, so that no path, line or markup can hide in one. A game's ID keeps to it too. C
// and C++ include it alike.

#ifndef CSU_SAVE_FOLDER_NAME_H
#define CSU_SAVE_FOLDER_NAME_H

#include <stddef.h>

#include "csu_paths.h"

#define SAVE_FOLDER_NAME_MAX 31

/** Whether a byte may be in a save folder's name. */
static inline int save_folder_name_byte(char byte)
{
    return (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') || byte == '-' ||
           byte == '_';
}

/** Whether bytes [name, name + length) are a save folder's name. */
static inline int save_folder_name_valid(const char *name, size_t length)
{
    if (length == 0 || length > SAVE_FOLDER_NAME_MAX)
    {
        return 0;
    }
    for (size_t i = 0; i < length; ++i)
    {
        if (!save_folder_name_byte(name[i]))
        {
            return 0;
        }
    }
    return 1;
}

/**
 * Whether bytes [name, name + length) are the app's own save, the user's sign-in and lists
 * (CSU_USER_SAVE_FOLDER), which is never synced, copied or listed with the user's saves.
 */
static inline int save_folder_is_app_save(const char *name, size_t length)
{
    static const char kAppSave[] = CSU_USER_SAVE_FOLDER;
    if (length != sizeof kAppSave - 1)
    {
        return 0;
    }
    for (size_t i = 0; i < length; ++i)
    {
        if (name[i] != kAppSave[i])
        {
            return 0;
        }
    }
    return 1;
}

#endif
