// SPDX-License-Identifier: GPL-3.0-or-later
#include "current_lists_rule.h"

#include "csu_paths.h"
#include "sys_prx_for_user.h"

const char *current_lists_target(const char *user_folder, int user_has_menu)
{
    return user_has_menu && _sys_strlen(user_folder) == CSU_LIST_FOLDER_LENGTH ? user_folder
                                                                               : CSU_SIGNED_OUT_DIR;
}
