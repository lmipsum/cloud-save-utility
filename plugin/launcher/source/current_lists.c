// SPDX-License-Identifier: GPL-3.0-or-later
#include "current_lists.h"

#include "cobra_map.h"
#include "csu_file.h"
#include "csu_log.h"
#include "csu_paths.h"
#include "csu_text.h"
#include "current_lists_rule.h"
#include "user_lists.h"

void current_lists_follow(int32_t user)
{
    char folder[USER_LISTS_DIR_BYTES] = "";
    char menu[USER_LISTS_DIR_BYTES - 1 + sizeof CSU_MENU_LIST_FILE];
    int has_menu = 0;
    if (user_lists_directory_of(user, folder))
    {
        const size_t length = csu_text_append(menu, 0, sizeof menu, folder);
        csu_text_append(menu, length, sizeof menu, CSU_MENU_LIST_FILE);
        has_menu = csu_file_exists(menu);
    }
    if (cobra_map_path(CSU_CURRENT_DIR, current_lists_target(folder, has_menu)) != 0)
    {
        csu_log_value("current lists not mapped, user", (uint32_t)user);
    }
}

void current_lists_forget(void)
{
    cobra_map_path(CSU_CURRENT_DIR, NULL);
}
