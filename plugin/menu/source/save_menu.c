// SPDX-License-Identifier: GPL-3.0-or-later
#include "save_menu.h"

#include <stdint.h>

#include "batch_menu.h"
#include "delete_page.h"
#include "destination_user.h"
#include "info_page.h"
#include "kept_notice.h"
#include "kept_saves.h"
#include "menu_text.h"
#include "save_batch.h"

/** A row of a save's information page: its label and the record's field it shows. */
typedef struct
{
    menu_label label;
    int field;
} save_row;

/** The rows explore_plugin's Information shows for a save. */
static const save_row kSaveRows[] = {
    {{"msg_title", 1}, ROW_INDEX_RECORD_FIELD_TITLE},
    {{"msg_subtitle", 1}, ROW_INDEX_RECORD_FIELD_SUBTITLE},
    {{"msg_updated_date", 1}, ROW_INDEX_RECORD_FIELD_UPDATED},
    {{"msg_size", 1}, ROW_INDEX_RECORD_FIELD_SIZE},
    {{"msg_info_detail", 1}, ROW_INDEX_RECORD_FIELD_DETAIL},
};

#define SAVE_ROWS ((int)(sizeof kSaveRows / sizeof kSaveRows[0]))

/** The record's fields the delete question shows, in its page's texts. */
static const int kDeleteFields[DELETE_PAGE_TEXTS] = {
    [DELETE_PAGE_TITLE] = ROW_INDEX_RECORD_FIELD_TITLE,
    [DELETE_PAGE_DATE] = ROW_INDEX_RECORD_FIELD_UPDATED,
    [DELETE_PAGE_SIZE] = ROW_INDEX_RECORD_FIELD_SIZE,
};

/**
 * The delete question, which the Saved Data Utility (ps3_savedata_plugin) asks; that plugin is not
 * loaded on the XMB, so the save menu's RCO has a copy under its label.
 */
static const menu_label kDeleteQuestion = {"msg_savedata_delete_ask", 0};

/** Opens the save's information page, its rows' values from the target; 0 when it did not open. */
static int show_information(int view, const menu_target *target)
{
    info_row rows[SAVE_ROWS];
    for (int i = 0; i < SAVE_ROWS; ++i)
    {
        rows[i].label = kSaveRows[i].label;
        rows[i].value = menu_target_field(target, kSaveRows[i].field);
        rows[i].value_units = NULL;
    }
    return info_page_open(view, rows, SAVE_ROWS, XMB_BACKDROP_INFO);
}

/** The delete question's answer: Yes has the app delete the save. */
static void on_delete_answer(int result, void *data)
{
    delete_page_finish((int)(uintptr_t)data, result, save_batch_of_save,
                       ROW_INDEX_RECORD_FIELD_SAVE_NAME);
}

/**
 * Shows the notice when the logged-in user has the save, as a delete would leave it in the cloud:
 * the notice comes over the delete page in place of the question, and the menu ends once it is
 * read.
 * @param view the save menu's view
 * @param name the save's folder name
 * @param values the delete page's texts, as the question would have them
 * @return 1 when the save is the user's, its notice shown or the pages closed; 0 when not
 */
static int show_kept(int view, const char *name, const delete_page_value *values)
{
    destination user;
    if (!destination_current_user(&user) || !kept_saves_user_has(&user, name))
    {
        return 0;
    }
    kept_notice_open(view, values);
    return 1;
}

/** Asks whether to delete the save, its texts on the delete page. */
static void ask_delete(int view, const menu_target *target)
{
    delete_page_value values[DELETE_PAGE_TEXTS];
    for (int i = 0; i < DELETE_PAGE_TEXTS; ++i)
    {
        values[i].text = menu_target_field(target, kDeleteFields[i]);
        values[i].units = NULL;
    }
    if (show_kept(view, menu_target_field(target, ROW_INDEX_RECORD_FIELD_SAVE_NAME), values))
    {
        return;
    }
    delete_page_open(view, values, menu_text(&kDeleteQuestion), on_delete_answer);
}

enum menu_end save_menu_run(int view, enum menu_action action, const menu_target *target)
{
    switch (action)
    {
    case MENU_ACTION_COPY:
        return batch_menu_copy_save(view, target);
    case MENU_ACTION_DELETE:
        // A page counts as open either way: the question closes its pages itself, also when its
        // dialog did not open.
        ask_delete(view, target);
        return MENU_END_PAGE_OPEN;
    case MENU_ACTION_INFO:
        return show_information(view, target) ? MENU_END_PAGE_OPEN : MENU_END_CLOSE;
    case MENU_ACTION_DELETE_MULTIPLE:
        return batch_menu_select(view, BATCH_DELETE_SELECTED, target);
    case MENU_ACTION_COPY_MULTIPLE:
        return batch_menu_select(view, BATCH_COPY_SELECTED, target);
    default:
        return MENU_END_CLOSE;
    }
}
