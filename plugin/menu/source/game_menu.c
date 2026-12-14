// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_menu.h"

#include <stddef.h>
#include <stdint.h>

#include "batch_menu.h"
#include "delete_page.h"
#include "destination_user.h"
#include "game_folder_texts.h"
#include "info_page.h"
#include "kept_saves.h"
#include "menu_text.h"
#include "save_batch.h"
#include "widget_text.h"

/**
 * @name explore_plugin's Information rows for a folder
 * Its name and how many saves it has (game_folder_texts_count).
 * @{
 */
static const menu_label kFolderLabel = {"msg_folder", 1};
static const menu_label kCountLabel = {"msg_savedata_count", 1};
/** @} */

/** The information page's rows: the folder's name and its count of saves. */
#define FOLDER_ROWS 2

/**
 * The delete question's answer without a notice before it: Yes has the app delete all the game's
 * saves in the cloud.
 */
static void on_delete_all_answer(int result, void *data)
{
    delete_page_finish((int)(uintptr_t)data, result, save_batch_of_game,
                       ROW_INDEX_RECORD_FIELD_GAME_ID);
}

/**
 * Deletes the game's saves: when the logged-in user has some, which the delete leaves in the
 * cloud, a notice for each first (batch_menu_delete_game); else the question at once.
 */
static enum menu_end delete_game(int view, const menu_target *target)
{
    // Without a logged-in user no save is kept, and the saves need not be read for the notices.
    destination user;
    if (destination_current_user(&user))
    {
        save_batch *saves =
            save_batch_of_game(menu_target_field(target, ROW_INDEX_RECORD_FIELD_GAME_ID));
        if (saves != NULL)
        {
            if (kept_saves_leave_out_user(&user, saves) > 0)
            {
                return batch_menu_delete_game(view, saves);
            }
            save_batch_free(saves);
        }
    }
    unsigned short count_units[WIDGET_TEXT_UNITS];
    const int valid = game_folder_texts_count(
        menu_target_field(target, ROW_INDEX_RECORD_FIELD_COUNT), count_units);
    delete_page_value values[DELETE_PAGE_TEXTS];
    game_folder_texts_delete_page(target, valid ? count_units : NULL, values);
    // A page counts as open either way: the question closes its pages itself, also when its dialog
    // did not open.
    delete_page_open(view, values, game_folder_texts_delete_question(), on_delete_all_answer);
    return MENU_END_PAGE_OPEN;
}

enum menu_end game_menu_run(int view, enum menu_action action, const menu_target *target)
{
    if (action == MENU_ACTION_COPY)
    {
        return batch_menu_copy_game(view, target);
    }
    if (action == MENU_ACTION_DELETE)
    {
        return delete_game(view, target);
    }
    if (action != MENU_ACTION_INFO)
    {
        return MENU_END_CLOSE;
    }
    const char *count = menu_target_field(target, ROW_INDEX_RECORD_FIELD_COUNT);
    unsigned short count_units[WIDGET_TEXT_UNITS];
    const int valid = game_folder_texts_count(count, count_units);
    const info_row rows[FOLDER_ROWS] = {
        {kFolderLabel, menu_target_field(target, ROW_INDEX_RECORD_FIELD_TITLE), NULL},
        {kCountLabel, NULL, valid ? count_units : NULL},
    };
    return info_page_open(view, rows, FOLDER_ROWS, XMB_BACKDROP_INFO) ? MENU_END_PAGE_OPEN
                                                                      : MENU_END_CLOSE;
}
