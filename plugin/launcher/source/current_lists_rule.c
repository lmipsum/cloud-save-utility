// SPDX-License-Identifier: GPL-3.0-or-later
#include "current_lists_rule.h"

#include "csu_paths.h"
#include "csu_text.h"

const char *current_lists_target(const char *user_folder, int user_has_menu)
{
    return user_has_menu && csu_text_length(user_folder) == CSU_LIST_FOLDER_LENGTH
               ? user_folder
               : CSU_SIGNED_OUT_DIR;
}
