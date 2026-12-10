// SPDX-License-Identifier: GPL-3.0-or-later
#include "item_menu.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "focused_row.h"
#include "menu_target.h"
#include "menu_view.h"
#include "csu_plugin_paths.h"
#include "csu_file.h"
#include "vsh_types.h"

/** Whether the save menu is open or loading: its target is there from its request to its end. */
static int menu_busy(void)
{
    return menu_view_loaded() || csu_file_exists(CSU_MENU_TARGET);
}

int item_menu_open_for_record(launcher_state *state, enum menu_place place, xmb_view shown,
                              const char *folder, const char *record)
{
    // A second press while the view still loads must not load it again.
    if (menu_busy() || !menu_target_write(place, shown, folder, record))
    {
        return 0;
    }
    if (!menu_view_load(state))
    {
        cellFsUnlink(CSU_MENU_TARGET);
        return 0;
    }
    return 1;
}

void item_menu_open_for_focused_item(launcher_state *state)
{
    if (menu_busy())
    {
        return;
    }
    enum menu_place place = MENU_PLACE_OTHER;
    xmb_view shown;
    char folder[MENU_TARGET_FOLDER_BYTES];
    char *record = focused_row_record(&place, &shown, folder);
    if (record == NULL)
    {
        return;
    }
    item_menu_open_for_record(state, place, shown, folder, record);
    vsh_delete(record);
}
