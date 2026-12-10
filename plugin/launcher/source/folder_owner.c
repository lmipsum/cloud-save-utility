// SPDX-License-Identifier: GPL-3.0-or-later
#include "folder_owner.h"

#include <stddef.h>

#include "csu_paths.h"
#include "csu_text.h"
#include "list_files.h"

// Where the folder row's source starts in its file, as the app's XmbLists writes it.
#define SOURCE_START "src=\""

int folder_owner_changed(const folder_owner_seen *seen, int32_t user, int has_menu)
{
    return seen->user != user || seen->has_menu != has_menu;
}

int folder_owner_point(char *text, const char *user_folder, int user_has_menu)
{
    const char *found = csu_text_find(text, SOURCE_START);
    if (found == NULL)
    {
        return 0;
    }
    const size_t source = (size_t)(found - text) + sizeof SOURCE_START - 1;
    if (list_file_folder(text + source) == 0)
    {
        return 0;
    }
    const char *target = user_has_menu && csu_text_length(user_folder) == CSU_LIST_DIR_LENGTH
                             ? user_folder
                             : CSU_SIGNED_OUT_DIR;
    const size_t folder = source + sizeof CSU_XMB_URL_HOST - 1;
    if (csu_text_equals_n(text + folder, CSU_LIST_DIR_LENGTH, target))
    {
        return 0;
    }
    for (size_t i = 0; i < CSU_LIST_DIR_LENGTH; ++i)
    {
        text[folder + i] = target[i];
    }
    return 1;
}
