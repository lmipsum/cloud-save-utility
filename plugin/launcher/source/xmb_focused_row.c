// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb_focused_row.h"

#include <stddef.h>

#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "explore_query.h"
#include "list_file_row_key.h"
#include "list_files.h"
#include "list_switch.h"
#include "row_index_find.h"
#include "user_lists.h"
#include "vsh_types.h"
#include "xmb_item_text.h"
#include "xmb_list.h"

/**
 * @name Room for an item's title and description as UTF-8
 * @{
 */
#define TITLE_BYTES 256
#define INFO_BYTES 512
/** @} */

/**
 * Where the list the user is on is, by the list file it was opened from, and its view.
 * @param shown receives the view the list shows
 */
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
 * The URL of the list the user is on, and whether it is one of the app's, the folder row's own
 * among them, which opens the menu's list.
 * @param text receives the URL, EXPLORE_URL_MAX bytes
 * @return nonzero when it is one of the app's; 0 too when no URL is found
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

/**
 * The list folder whose index has the rows of the list a URL names: the list's own folder, or,
 * for a list elsewhere, the logged-in user's.
 * @param url the list's URL
 * @param on_app_list whether the URL is of one of the app's lists
 * @param folder receives it, NUL-ended; MENU_TARGET_FOLDER_BYTES
 * @return 0 when no folder is known
 */
static int rows_folder(const char *url, int on_app_list, char *folder)
{
    const size_t length = on_app_list && list_file_folder(url) != 0
                              ? list_file_path(url, "", folder, MENU_TARGET_FOLDER_BYTES)
                              : user_lists_path("", folder, MENU_TARGET_FOLDER_BYTES);
    return length == CSU_LIST_FOLDER_LENGTH;
}

/**
 * The record of the focused row of a list, as xmb_focused_row_find() finds it.
 * @param list the PhXmList the user is on
 * @param item its focused PhXmItem
 * @param folder receives the list folder whose index has it; MENU_TARGET_FOLDER_BYTES
 * @return on the VSH's heap (vsh_delete); NULL when not found
 */
static char *find_in_folder(const void *list, void *item, char *folder)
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
    char key[LIST_FILE_ROW_KEY_BYTES];
    char rows[USER_LISTS_ROWS_PATH_BYTES];
    const int on_app_list = app_list_url(url);
    const int keyed = on_app_list && list_file_row_key(url, xmb_list_focused_index(list), key);
    if (!rows_folder(url, on_app_list, folder))
    {
        return NULL;
    }
    const size_t length = csu_text_append(rows, csu_text_append(rows, 0, sizeof rows, folder),
                                          sizeof rows, CSU_ROWS_FILE_NAME);
    return length == sizeof rows - 1 ? row_index_find(rows, title, info, keyed ? key : NULL) : NULL;
}

char *xmb_focused_row_find(const void *list, void *item)
{
    char folder[MENU_TARGET_FOLDER_BYTES];
    return find_in_folder(list, item, folder);
}

char *xmb_focused_row_record(enum menu_place *place, xmb_view *shown, char *folder)
{
    void *list = xmb_focused_list();
    void *item = list != NULL ? xmb_list_item(list, xmb_list_focused_index(list)) : NULL;
    if (item == NULL)
    {
        return NULL;
    }
    char *record = find_in_folder(list, item, folder);
    if (record != NULL)
    {
        *place = focused_place(shown);
    }
    return record;
}

int xmb_focused_row_is_target(void)
{
    enum menu_place place = MENU_PLACE_OTHER;
    xmb_view shown;
    char folder[MENU_TARGET_FOLDER_BYTES];
    char *record = xmb_focused_row_record(&place, &shown, folder);
    if (record == NULL)
    {
        return 0;
    }
    const int same = menu_target_is(place, shown, folder, record);
    vsh_delete(record);
    return same;
}
