// SPDX-License-Identifier: GPL-3.0-or-later
#include "focused_row.h"

#include <stddef.h>

#include "explore_query.h"
#include "list_files.h"
#include "list_row_key.h"
#include "list_switch.h"
#include "plugin_paths.h"
#include "row_index.h"
#include "user_lists.h"
#include "vsh_types.h"
#include "xmb_item_text.h"
#include "xmb_list.h"

// Room for an item's title and description as UTF-8.
#define TITLE_BYTES 256
#define INFO_BYTES 512
// Room for the path of a list folder's row index.

/** Where the list the user is on is, by the list file it was opened from, and its view. */
static enum menu_place focused_place(xmb_view *shown)
{
    switch (list_switch_current(shown))
    {
    case LIST_FILE_MENU:
        return MENU_PLACE_CLOUD;
    case LIST_FILE_SAVES:
        return MENU_PLACE_GAME_FOLDER;
    default:
        return MENU_PLACE_OTHER;
    }
}

/**
 * The URL of the list the user is on, when it is one of the app's, the folder row's own among
 * them, which opens the menu's list.
 * @param text receives it, EXPLORE_URL_MAX
 */
static int app_list_url(char *text)
{
    explore_url url;
    if (!explore_query_url(&url))
    {
        return 0;
    }
    explore_url_copy(&url, text);
    return list_file_is_apps(text);
}

char *focused_row_find(const void *list, void *item)
{
    // A row is known by its title and description together, as the app's index has them.
    char title[TITLE_BYTES];
    char info[INFO_BYTES];
    xmb_item_text(item, ITEM_TITLE_PART, title, sizeof title);
    xmb_item_text(item, ITEM_INFO_PART, info, sizeof info);
    // Rows alike, as two saves of a game stored in the same minute with the same size, are told
    // apart by the focused row's key, found first so that the index is read once. The index is
    // the one of the list's folder; a list elsewhere is looked up in the logged-in user's.
    char url[EXPLORE_URL_MAX];
    char key[LIST_ROW_KEY_BYTES];
    char rows[USER_LISTS_ROWS_PATH_BYTES];
    const int on_app_list = app_list_url(url);
    const int keyed = on_app_list && list_row_key(url, xmb_list_focused_index(list), key);
    const size_t rows_length = on_app_list && list_file_folder(url) != 0
                                   ? list_file_path(url, CSU_ROWS_FILE_NAME, rows, sizeof rows)
                                   : user_lists_path(CSU_ROWS_FILE_NAME, rows, sizeof rows);
    return rows_length > 0 ? row_index_find(rows, title, info, keyed ? key : NULL) : NULL;
}

char *focused_row_record(enum menu_place *place, xmb_view *shown)
{
    void *list = xmb_focused_list();
    void *item = list != NULL ? xmb_list_item(list, xmb_list_focused_index(list)) : NULL;
    if (item == NULL)
    {
        return NULL;
    }
    char *record = focused_row_find(list, item);
    if (record != NULL)
    {
        *place = focused_place(shown);
    }
    return record;
}

int focused_row_is_target(void)
{
    enum menu_place place = MENU_PLACE_OTHER;
    xmb_view shown;
    char *record = focused_row_record(&place, &shown);
    if (record == NULL)
    {
        return 0;
    }
    const int same = menu_target_is(place, shown, record);
    vsh_delete(record);
    return same;
}
