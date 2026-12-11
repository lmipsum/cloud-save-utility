// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_menu.h"

#include <stddef.h>
#include <stdint.h>

#include "app_action.h"
#include "batch_flow_start.h"
#include "batch_question.h"
#include "batch_tick.h"
#include "button_hints.h"
#include "conflict_page.h"
#include "copy_conflict.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "destination_page.h"
#include "destination_user.h"
#include "list_page.h"
#include "local_saves.h"
#include "menu_text.h"
#include "overwrite_dialog.h"
#include "pad.h"
#include "paf.h"
#include "question_dialog.h"
#include "select_page.h"
#include "sys_prx_for_user.h"
#include "vshcommon.h"
#include "xmb_backdrop.h"

/** Room for the copy action's first line, the longest being "copy:user:" and 8 digits. */
#define ACTION_LINE_BYTES 32

/**
 * @name The Saved Data Utility's texts
 * The XMB's plugins have no texts like them, so the save menu's RCO has a copy under their labels.
 * @{
 */
static const menu_label kDeleteQuestion = {"msg_savedata_delete_plural_ask", 0};
static const menu_label kCopyQuestion = {"msg_savedata_copy_ask2", 0};
static const menu_label kCancelQuestion = {"msg_copy_cancel_ask", 0};
static const menu_label kRefusal = {"msg_error_same_savedata_cannot_copy", 0};
static const menu_label kCopyError = {"msg_error_copy", 0};
/** @} */

/**
 * The copy action's first line for the flow's destination: the cloud's, for the saves' place.
 * @return its length; 0 when it does not fit
 */
static size_t copy_line(const batch_flow *flow, char *text, size_t room)
{
    return flow->chosen.kind == DESTINATION_CLOUD
               ? app_action_upload_line(&flow->source, text, room)
               : app_action_copy_line(&flow->chosen, text, room);
}

/** Leaves the copy of the saves still selected for the app, and ends; none left ends only. */
static void finish_copy(batch_flow *flow)
{
    char first_line[ACTION_LINE_BYTES];
    uint32_t kilobytes = 0;
    const int copied = copy_line(flow, first_line, sizeof first_line) > 0 &&
                       save_batch_selected(flow->saves, &kilobytes) > 0 &&
                       app_action_write_batch(first_line, flow->saves);
    batch_question_finish(flow, copied ? MENU_END_START_APP : MENU_END_CLOSE);
}

/**
 * Goes through the saves the destination has already, a conflict page each, then leaves the copy
 * of those still selected for the app.
 */
static void start_conflicts(batch_flow *flow)
{
    flow->conflict = copy_conflict_next(&flow->chosen, flow->saves, 0);
    flow->conflicts = copy_conflict_count(&flow->chosen, flow->saves);
    if (flow->conflict >= flow->saves->count)
    {
        finish_copy(flow);
    }
    else if (!conflict_page_show(flow))
    {
        batch_question_finish(flow, MENU_END_CLOSE);
    }
}

/** Opens the selection page; the flow ends when it does not open. */
static void show_selection(batch_flow *flow)
{
    if (!select_page_open(flow))
    {
        batch_question_finish(flow, MENU_END_CLOSE);
    }
}

/** Opens the destination chooser; the flow ends when it does not open. */
static void show_destinations(batch_flow *flow)
{
    if (!destination_page_open(flow))
    {
        csu_log("destinations not opened");
        batch_question_finish(flow, MENU_END_CLOSE);
    }
}

/**
 * The delete question's answer, as the Saved Data Utility takes it (ps3_savedata_plugin, ELF
 * 0x1e8d0; firmware not recorded): Yes leaves the delete for the app, O returns to the selection,
 * No ends.
 */
static void on_delete_answer(int result, void *data)
{
    (void)data;
    batch_flow *flow = batch_question_take_answer();
    if (flow == NULL)
    {
        return;
    }
    if (result == QUESTION_BACK)
    {
        select_page_resume(flow);
        return;
    }
    const int deleted =
        result == QUESTION_YES && app_action_write_batch(APP_ACTION_DELETE_SAVES, flow->saves);
    batch_question_finish(flow, deleted ? MENU_END_START_APP : MENU_END_CLOSE);
}

/** The copy's error is read: the flow ends, as the system's copy ends at its error. */
static void on_copy_error_read(int result, void *data)
{
    (void)result;
    (void)data;
    batch_flow *flow = batch_question_take_answer();
    if (flow != NULL)
    {
        batch_question_finish(flow, MENU_END_CLOSE);
    }
}

/**
 * The question whether to copy the user's saves to the cloud, answered as the delete question is:
 * Yes copies them, the saves the cloud has after a conflict page each; O returns to the selection;
 * No ends.
 */
static void on_copy_answer(int result, void *data)
{
    (void)data;
    batch_flow *flow = batch_question_take_answer();
    if (flow == NULL)
    {
        return;
    }
    if (result == QUESTION_BACK)
    {
        select_page_resume(flow);
        return;
    }
    if (result != QUESTION_YES)
    {
        batch_question_finish(flow, MENU_END_CLOSE);
        return;
    }
    list_page_close_dialog(flow);
    // The cloud's saves are read once for every save the copy asks of. Unread, the copy would not
    // know which saves it replaces there, so it ends at the system's copy error without asking the
    // app for anything.
    flow->chosen.saves = save_batch_of_cloud();
    if (flow->chosen.saves == NULL)
    {
        csu_log("the cloud's saves not read");
        batch_question_ask(flow, &kCopyError, QUESTION_NOTICE, on_copy_error_read);
        return;
    }
    start_conflicts(flow);
}

/** The single save's refusal is read: the chooser it was over takes the input again. */
static void on_refusal_read(int result, void *data)
{
    (void)result;
    (void)data;
    batch_flow *flow = batch_question_take_answer();
    if (flow == NULL)
    {
        return;
    }
    flow->step = BATCH_STEP_DESTINATION;
    list_page_dim_dialog(flow, 0);
    button_hints_show(BACK_HINT_BACK);
    // The dialog takes the input back to its own page once this handler is done.
    batch_question_refocus_list_dialog(flow);
}

/** The question whether to cancel the copy: Yes ends the flow, No returns to the conflict. */
static void on_cancel_answer(int result, void *data)
{
    (void)data;
    batch_flow *flow = batch_question_take_answer();
    if (flow == NULL)
    {
        return;
    }
    if (result == QUESTION_YES)
    {
        batch_question_finish(flow, MENU_END_CLOSE);
        return;
    }
    conflict_page_resume(flow);
}

/**
 * The question whether to overwrite, as the Saved Data Utility takes it (ps3_savedata_plugin,
 * 4.82/4.88, ELF 0x18bdc): Yes answers the conflict page with Overwrite and Save, anything else
 * shows the page for the save again.
 */
static void on_overwrite_answer(int result, void *data)
{
    (void)data;
    batch_flow *flow = batch_question_take_answer();
    if (flow == NULL)
    {
        return;
    }
    // The conflict page is open still, under the question that is going with its contents.
    flow->step = BATCH_STEP_CONFLICT;
    if (result == QUESTION_YES)
    {
        batch_menu_conflict_answered(flow, 1, flow->apply_to_all);
        return;
    }
    conflict_page_resume(flow);
}

/** Starts a flow on the list page; its first page follows. NULL when it did not start. */
static batch_flow *start(int view, enum batch_kind kind, save_batch *saves)
{
    if (saves == NULL)
    {
        csu_log("no saves for the batch");
        return NULL;
    }
    batch_flow *flow = batch_flow_start(view, kind, saves);
    if (flow != NULL)
    {
        list_page_open(view);
        batch_tick_start(flow);
    }
    return flow;
}

enum menu_end batch_menu_copy_save(int view, const menu_target *target)
{
    batch_flow *flow =
        start(view, BATCH_COPY_SAVE,
              save_batch_of_save(menu_target_field(target, ROW_INDEX_RECORD_FIELD_SAVE_NAME)));
    if (flow == NULL)
    {
        return MENU_END_CLOSE;
    }
    show_destinations(flow);
    return MENU_END_PAGE_OPEN;
}

enum menu_end batch_menu_copy_game(int view, const menu_target *target)
{
    batch_flow *flow =
        start(view, BATCH_COPY_GAME,
              save_batch_of_game(menu_target_field(target, ROW_INDEX_RECORD_FIELD_GAME_ID)));
    if (flow == NULL)
    {
        return MENU_END_CLOSE;
    }
    show_destinations(flow);
    return MENU_END_PAGE_OPEN;
}

/**
 * The view of the saves to choose from with the saves of the row's list, as the app's
 * XmbSelectView names it: all saves, or a game folder's, in the list's sort.
 * @return 0 when the row's game ID names no view (save_batch_view_id)
 */
static size_t selection_view(const menu_target *target, char *view_id, size_t room)
{
    const char sort =
        xmb_view_is_sort(target->head.shown.sort) ? target->head.shown.sort : xmb_view_read().sort;
    const char *game_id = target->head.place == MENU_PLACE_GAME_FOLDER
                              ? menu_target_field(target, ROW_INDEX_RECORD_FIELD_SAVE_GAME_ID)
                              : NULL;
    return save_batch_view_id(sort, game_id, view_id, room);
}

enum menu_end batch_menu_select(int view, enum batch_kind kind, const menu_target *target)
{
    char view_id[BATCH_VIEW_BYTES];
    if (selection_view(target, view_id, sizeof view_id) == 0)
    {
        csu_log("no selection view for the row");
        return MENU_END_CLOSE;
    }
    batch_flow *flow = start(view, kind, save_batch_of_view(view_id));
    if (flow == NULL)
    {
        return MENU_END_CLOSE;
    }
    csu_text_append(flow->select_view, 0, sizeof flow->select_view, view_id);
    flow->start_row =
        save_batch_index(flow->saves, menu_target_field(target, ROW_INDEX_RECORD_FIELD_SAVE_NAME));
    show_selection(flow);
    return MENU_END_PAGE_OPEN;
}

/**
 * The single save's overwrite question's answer, as the Saved Data Utility's copy takes it: Yes
 * copies the save over the cloud's, anything else ends the copy.
 */
static void on_save_overwrite_answer(int result, void *data)
{
    (void)data;
    batch_flow *flow = batch_question_take_answer();
    if (flow == NULL)
    {
        return;
    }
    if (result != QUESTION_YES)
    {
        batch_question_finish(flow, MENU_END_CLOSE);
        return;
    }
    copy_conflict_answer(&flow->chosen, flow->saves, 0, 1, 0);
    finish_copy(flow);
}

/** Asks the overwrite question, with the copy's source and destination laid out in it. */
static void ask_overwrite(batch_flow *flow, question_answer on_answer)
{
    unsigned short text[BATCH_QUESTION_UNITS];
    overwrite_dialog_text(flow, text, BATCH_QUESTION_UNITS);
    batch_question_ask_text(flow, text, QUESTION_OVERWRITE, on_answer);
}

/**
 * The single save of a place to copy, selected; NULL when it is not there or cannot be copied, as
 * Copy Multiple never selects such a save (local_saves.h).
 */
static save_batch *upload_save_of(const destination *source, const char *name)
{
    char savedata[BATCH_FILE_BYTES];
    if (destination_savedata_folder(source, savedata, sizeof savedata) == 0)
    {
        return NULL;
    }
    save_batch *saves = local_saves_of_save(savedata, name);
    if (saves != NULL && saves->saves[0].locked)
    {
        csu_log("save cannot be copied");
        save_batch_free(saves);
        return NULL;
    }
    return saves;
}

/**
 * Asks whether to overwrite the cloud's save of the single save's name: the question shows alone,
 * without the save beside it, over the wallpaper alone, as the system's copy asks it
 * (xmb_backdrop.h).
 */
static void ask_save_overwrite(batch_flow *flow)
{
    list_page_show_save(flow, NULL);
    xmb_backdrop_set(XMB_BACKDROP_NONE);
    ask_overwrite(flow, on_save_overwrite_answer);
}

/**
 * The single save's copy question's answer, as Copy Multiple's is taken: Yes copies the save, once
 * the overwrite question is answered Yes when the cloud has a save of its name; anything else
 * ends the copy, as the save has no selection for O to return to.
 */
static void on_save_copy_answer(int result, void *data)
{
    (void)data;
    batch_flow *flow = batch_question_take_answer();
    if (flow == NULL)
    {
        return;
    }
    if (result != QUESTION_YES)
    {
        batch_question_finish(flow, MENU_END_CLOSE);
        return;
    }
    if (flow->chosen.saves != NULL && copy_conflict_exists(&flow->chosen, &flow->saves->saves[0]))
    {
        ask_save_overwrite(flow);
        return;
    }
    finish_copy(flow);
}

enum menu_end batch_menu_upload_save(int view, const destination *source, const char *name,
                                     const char *device)
{
    char first_line[ACTION_LINE_BYTES];
    save_batch *saves = upload_save_of(source, name);
    if (saves == NULL || app_action_upload_line(source, first_line, sizeof first_line) == 0)
    {
        if (saves != NULL)
        {
            save_batch_free(saves);
        }
        return MENU_END_CLOSE;
    }
    batch_flow *flow = start(view, BATCH_UPLOAD_SAVE, saves);
    if (flow == NULL)
    {
        return MENU_END_CLOSE;
    }
    // Unread, the cloud's saves cannot tell whether the copy replaces one: the app asks then.
    flow->chosen = (destination){DESTINATION_CLOUD, 0, save_batch_of_cloud()};
    flow->source = *source;
    if (_sys_strlen(device) < sizeof flow->source_device)
    {
        csu_text_append(flow->source_device, 0, sizeof flow->source_device, device);
    }
    // Asked as Copy Multiple asks it, the save shown beside the question, over the system's own
    // faded list of the destinations, of which the cloud is the only one.
    if (!destination_page_open_faded(flow))
    {
        csu_log("destinations not opened");
    }
    list_page_show_selected(flow);
    batch_question_ask(flow, &kCopyQuestion, QUESTION_COPY, on_save_copy_answer);
    return MENU_END_PAGE_OPEN;
}

/** The batch of a place's saves, from their folder: the selection lists them from a query. */
static save_batch *place_saves(const destination *source)
{
    char savedata[BATCH_FILE_BYTES];
    if (destination_savedata_folder(source, savedata, sizeof savedata) == 0)
    {
        csu_log("no savedata folder");
        return NULL;
    }
    return local_saves_of(savedata);
}

enum menu_end batch_menu_upload(int view, const destination *source, const char *query,
                                const char *device)
{
    if (_sys_strlen(query) + 1 > BATCH_QUERY_BYTES || query[0] == '\0')
    {
        csu_log("no query of the saves");
        return MENU_END_CLOSE;
    }
    batch_flow *flow = start(view, BATCH_UPLOAD_SELECTED, place_saves(source));
    if (flow == NULL)
    {
        return MENU_END_CLOSE;
    }
    // The saves go to the cloud, which the user does not choose.
    flow->chosen = (destination){DESTINATION_CLOUD, 0, NULL};
    flow->source = *source;
    csu_text_append(flow->source_query, 0, sizeof flow->source_query, query);
    if (_sys_strlen(device) < sizeof flow->source_device)
    {
        csu_text_append(flow->source_device, 0, sizeof flow->source_device, device);
    }
    // The system's list of the saves has its own order, which the save's place in its folder does
    // not tell: it starts on its first row, focused again once the list is up, as explore_plugin
    // focuses its own dialogs' first row.
    flow->start_row = 0;
    show_selection(flow);
    return MENU_END_PAGE_OPEN;
}

void batch_menu_selection_done(batch_flow *flow)
{
    list_page_show_panel(flow->view, 0);
    list_page_show_counts(flow->view, NULL);
    if (flow->kind == BATCH_DELETE_SELECTED || flow->kind == BATCH_UPLOAD_SELECTED)
    {
        // The system's question is over its selection page, whose list stays for O to return to;
        // the copy's is asked as the delete's.
        list_page_show_dialog(flow, 0);
        list_page_show_selected(flow);
        if (flow->kind == BATCH_DELETE_SELECTED)
        {
            batch_question_ask(flow, &kDeleteQuestion, QUESTION_DELETE, on_delete_answer);
        }
        else
        {
            batch_question_ask(flow, &kCopyQuestion, QUESTION_COPY, on_copy_answer);
        }
        return;
    }
    list_page_close_dialog(flow);
    show_destinations(flow);
}

void batch_menu_back(batch_flow *flow)
{
    list_page_close_dialog(flow);
    if (flow->step == BATCH_STEP_DESTINATION && flow->kind == BATCH_COPY_SELECTED)
    {
        show_selection(flow);
        return;
    }
    batch_question_finish(flow, MENU_END_CLOSE);
}

void batch_menu_destination_chosen(batch_flow *flow)
{
    if (flow->kind == BATCH_COPY_SAVE &&
        copy_conflict_exists(&flow->chosen, &flow->saves->saves[0]))
    {
        // The system's refusal shows over its chooser, which stays, dimmed, for O to return to.
        list_page_dim_dialog(flow, 1);
        batch_question_ask(flow, &kRefusal, QUESTION_NOTICE, on_refusal_read);
        return;
    }
    list_page_close_dialog(flow);
    if (flow->kind == BATCH_COPY_SAVE)
    {
        finish_copy(flow);
        return;
    }
    start_conflicts(flow);
}

void batch_menu_conflict_answered(batch_flow *flow, int overwrite, int apply_to_all)
{
    flow->conflict =
        copy_conflict_answer(&flow->chosen, flow->saves, flow->conflict, overwrite, apply_to_all);
    if (flow->conflict >= flow->saves->count)
    {
        finish_copy(flow);
    }
    else if (!conflict_page_show(flow))
    {
        batch_question_finish(flow, MENU_END_CLOSE);
    }
}

void batch_menu_ask_overwrite(batch_flow *flow)
{
    conflict_page_hide_for_overwrite(flow);
    ask_overwrite(flow, on_overwrite_answer);
}

void batch_menu_ask_cancel(batch_flow *flow)
{
    conflict_page_hide(flow);
    batch_question_ask(flow, &kCancelQuestion, QUESTION_CANCEL, on_cancel_answer);
}
