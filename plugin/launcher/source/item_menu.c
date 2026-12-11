// SPDX-License-Identifier: GPL-3.0-or-later
#include "item_menu.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "csu_file.h"
#include "csu_plugin_paths.h"
#include "item_menu_rule.h"
#include "menu_target.h"
#include "menu_view.h"
#include "vsh_types.h"
#include "xmb_focused_row.h"

/**
 * Whether the save menu is open or loading: its target file is there from the request until the
 * menu ends.
 */
static int menu_busy(void)
{
    return menu_view_loaded() || csu_file_exists(CSU_MENU_TARGET);
}

/** What item_menu_open_for_record opens the menu for, handed through the claim's rule. */
typedef struct
{
    launcher_state *state;
    enum menu_place place;
    xmb_view shown;
    const char *folder;
    const char *record;
} open_request;

/**
 * Writes the target and asks for the view's load, while the caller holds the claim.
 * @param request an open_request
 * @return 1 when the load was asked for, else 0
 */
static int open_claimed(void *request)
{
    const open_request *open = (const open_request *)request;
    // A second press while the view still loads must not load it again.
    if (menu_busy() || !menu_target_write(open->place, open->shown, open->folder, open->record))
    {
        return 0;
    }
    if (!menu_view_load(open->state))
    {
        cellFsUnlink(CSU_MENU_TARGET);
        return 0;
    }
    return 1;
}

int item_menu_open_for_record(launcher_state *state, enum menu_place place, xmb_view shown,
                              const char *folder, const char *record)
{
    open_request request = {state, place, shown, folder, record};
    return item_menu_rule_open_once(&state->menu_opening, open_claimed, &request);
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
    char *record = xmb_focused_row_record(&place, &shown, folder);
    if (record == NULL)
    {
        return;
    }
    item_menu_open_for_record(state, place, shown, folder, record);
    vsh_delete(record);
}
