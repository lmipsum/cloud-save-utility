// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * ps3_savedata_plugin (4.82/4.88, ELF addresses): X on a row flips its box (0x20a84), Right gives
 * the panel the focus (0x20458), the panel's buttons push and Left on them returns to the list. Its
 * rows are those of the save's list (batch_flow.h source_query, upload_query.h), the user's saves,
 * a game's group of them or a USB device's, which its row callbacks build (0x206d4) and let go
 * (0x20600): which save a row is, its data names (db_row_data.h) as it is made. Its Copy Multiple
 * gives a made row its box (0x136f0), the box of a save that cannot be copied when its data says
 * so, and then (0x134a8) stops the row's colour timers 0x100002b and 0x100002c and sets its colour
 * styles 0x51 and 0x52 to grey 0.35 for such a save, white otherwise.
 */
#include "select_page.h"

#include <stddef.h>
#include <stdint.h>

#include "batch_menu.h"
#include "batch_question.h"
#include "check_box.h"
#include "csu_log.h"
#include "csu_paths.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "db_row_data.h"
#include "explore_command.h"
#include "flow_images.h"
#include "list_page.h"
#include "local_saves.h"
#include "menu_text.h"
#include "paf.h"
#include "save_query.h"
#include "save_thumbnail.h"
#include "savedata_keys.h"
#include "select_row_info.h"
#include "sys_prx_for_user.h"
#include "upload_query.h"
#include "user_lists.h"
#include "utf8.h"
#include "widget_look.h"
#include "xmb_list.h"

/**
 * Comes before the view in a list's URI: a view's file holds that view alone, which its URI still
 * names.
 */
#define SELECT_URI_VIEW "#"
/**
 * @name The focused row's look
 * ps3_savedata_plugin's selection list has row focus callbacks (ELF 0x21ab8 in, 0x21930 out).
 * With them, explore_plugin leaves the focused row's look to the plugin:
 * - the focus goes on to the row's data, through its interface 0x5f4253f120862463 (asked for at
 *   vtable +0x20): +0x24 (1, the row, 0) in, +0x28 (the row) out; that shows the row's texts;
 * - the row is lit: system_plugin's tex_default_text_field_focus in its texture slot 7, style 0x22
 *   of that part at 3, pulsing (BlinkStart, 20 ms) while the list has the input, still (BlinkEnd)
 *   otherwise; out, the texture goes, with BlinkEnd over 200 ms;
 * - the page's own sub-title text shows the row's sub-title, as explore_plugin's no longer does
 *   (select_row_info.h).
 * @{
 */
#define ROW_FOCUS_SLOT 7
#define ROW_FOCUS_STYLE 0x22
#define ROW_FOCUS_STYLE_VALUE 3
#define ROW_BLINK_MILLISECONDS 20.0f
#define ROW_BLINK_END_MILLISECONDS 200.0f
/** @} */
#define FOCUS_ROW_COMMAND "focus_segment_index -1 "
/** The rows either side of the focused one that the list may have made (it shows 8 at most). */
#define SELECT_ROWS_MADE 16
/** Room for a date as the system shows it. */
#define DATE_UNITS 64
#define ROW_COLOUR_TIMER 0x0100002b
#define ROW_COLOUR_TIMER_TOO 0x0100002c
#define ROW_COLOUR_STYLE 0x51
#define ROW_COLOUR_STYLE_TOO 0x52
#define ROW_DIMMED 0.35f

/**
 * The Saved Data Utility's prompts, which the XMB's plugins have none like; the save menu's RCO
 * has a copy under its labels.
 */
static const menu_label kCopyPrompt = {"msg_copy_savedata_select", 0};
static const menu_label kDeletePrompt = {"msg_delete_savedata_select", 0};

/**
 * The save of a row the list has made: the batch's save of the row's place, or for the user's
 * saves the one noted for the row's PhXmItem as the row was made. NULL when the row is none of the
 * batch's saves.
 */
static batch_save *save_of_row(const batch_flow *flow, uint32_t row, const void *item)
{
    const uint32_t save = flow->kind == BATCH_UPLOAD_SELECTED
                              ? select_made_rows_save(&flow->made, flow->saves, item)
                              : row;
    return save < flow->saves->count ? &flow->saves->saves[save] : NULL;
}

/**
 * Sets the boxes of the rows the list has made to the saves' states, with the animation; a row of
 * no save of the batch has none.
 */
static void show_boxes(const batch_flow *flow)
{
    void *list = list_page_dialog_list(flow);
    uint32_t first = 0;
    uint32_t end = 0;
    select_page_rows_made(flow, list, &first, &end);
    for (uint32_t row = first; row < end; ++row)
    {
        void *item = xmb_list_item(list, (int32_t)row);
        const batch_save *save = item != NULL ? save_of_row(flow, row, item) : NULL;
        if (save != NULL && !save->locked)
        {
            check_box_set(item, save->selected);
        }
    }
}

/** X on a row: its save is ticked or cleared; a save whose game forbids copying it stays clear. */
static void on_push(void *item_data, void *user, void *unused)
{
    (void)item_data;
    (void)unused;
    batch_flow *flow = batch_flow_live(user);
    void *list = flow != NULL ? list_page_dialog_list(flow) : NULL;
    const int32_t row = list != NULL ? xmb_list_focused_index(list) : -1;
    void *item = row >= 0 ? xmb_list_item(list, row) : NULL;
    batch_save *save = item != NULL ? save_of_row(flow, (uint32_t)row, item) : NULL;
    if (save == NULL || save->locked)
    {
        return;
    }
    save->selected = !save->selected;
    check_box_set(item, save->selected);
    list_page_show_counts(flow->view, flow->saves);
}

/** A row's colours, grey for a save that cannot be copied, as ps3_savedata_plugin's 0x134a8. */
static void dim_row(void *item, int dimmed)
{
    const float shade = dimmed ? ROW_DIMMED : 1.0f;
    const float colour[4] = {shade, shade, shade, 1.0f};
    PhHandler_KillTimerCB(item, ROW_COLOUR_TIMER);
    PhHandler_KillTimerCB(item, ROW_COLOUR_TIMER_TOO);
    widget_set_colour_style(item, ROW_COLOUR_STYLE, colour);
    widget_set_colour_style(item, ROW_COLOUR_STYLE_TOO, colour);
}

/**
 * A row of the user's saves is made: it is built as ps3_savedata_plugin builds its rows (its
 * 0x206d4), its save is noted from its data, with the date and the size the system's pages show
 * of it, and it gets its box and its colours. A save its data tells cannot be copied is locked; a
 * row of none of the batch's saves cannot be copied either.
 */
static void on_row_made(void *item_data, void *untraced, void *untraced_too, void *item)
{
    (void)untraced;
    (void)untraced_too;
    batch_flow *flow = batch_flow_open();
    void *heap = flow != NULL ? flow_image_heap(flow->view) : NULL;
    void *pool = flow != NULL ? flow_image_pool(flow) : NULL;
    if (heap == NULL || pool == NULL || !db_row_data_build(item_data, item, heap, pool))
    {
        return;
    }
    const uint32_t index =
        save_batch_index(flow->saves, db_row_data_text(item_data, SAVEDATA_KEY_FILE_NAME));
    batch_save *save = select_made_rows_note(&flow->made, flow->saves, item, index);
    if (save == NULL && index < flow->saves->count)
    {
        // Not noted: its save is no longer selected (select_made_rows.h).
        list_page_show_counts(flow->view, flow->saves);
    }
    if (save != NULL && !save->locked && db_row_data_cannot_copy(item_data))
    {
        save->locked = 1;
        if (save->selected)
        {
            save->selected = 0;
            list_page_show_counts(flow->view, flow->saves);
        }
    }
    const int copyable = save != NULL && !save->locked;
    if (copyable)
    {
        check_box_ensure(item, save->selected);
    }
    else
    {
        check_box_add_cannot_check(item);
    }
    dim_row(item, !copyable);
    if (save == NULL)
    {
        return;
    }
    unsigned short units[DATE_UNITS];
    char date[LOCAL_SAVES_DATE_BYTES];
    if (db_row_data_date(item_data, units, DATE_UNITS) &&
        utf8_from_utf16(units, date, sizeof date) > 0)
    {
        local_saves_set_date(flow->saves, index, date);
    }
    db_row_data_kilobytes(item_data, &save->kilobytes);
}

/** A row of the user's saves goes (ps3_savedata_plugin's 0x20600): its box, then its build. */
static void on_row_gone(void *untraced, void *untraced_too, void *built, void *item)
{
    (void)untraced;
    (void)untraced_too;
    batch_flow *flow = batch_flow_open();
    if (flow != NULL)
    {
        select_made_rows_forget(&flow->made, item);
    }
    if (item != NULL)
    {
        check_box_remove(item);
    }
    db_row_data_release(built, item);
}

/** The row of a PhXmItem in the selection list; -1 when it is none of the list's made rows. */
static int32_t row_of_item(const batch_flow *flow, void *item)
{
    void *list = list_page_dialog_list(flow);
    uint32_t first = 0;
    uint32_t end = 0;
    select_page_rows_made(flow, list, &first, &end);
    for (uint32_t row = first; row < end; ++row)
    {
        if (xmb_list_item(list, (int32_t)row) == item)
        {
            return (int32_t)row;
        }
    }
    return -1;
}

/**
 * The save a row that got the focus is, as select_row_info.h shows its texts: a save of the user's
 * saves brings its sub-title and detail with its row's data, which are kept for it then.
 * @return its place in the batch; -1 when none
 */
static int32_t focused_save(batch_flow *flow, void *item_data, void *item)
{
    const int32_t row = flow->kind == BATCH_UPLOAD_SELECTED ? 0 : row_of_item(flow, item);
    const batch_save *save = row >= 0 ? save_of_row(flow, (uint32_t)row, item) : NULL;
    if (save == NULL)
    {
        return -1;
    }
    if (flow->kind == BATCH_UPLOAD_SELECTED)
    {
        const char *subtitle = db_row_data_text(item_data, SAVEDATA_KEY_SUBTITLE);
        const char *detail = db_row_data_text(item_data, SAVEDATA_KEY_DETAIL);
        select_row_texts_keep(&flow->row_texts, save->name, subtitle != NULL ? subtitle : "",
                              detail != NULL ? detail : "");
    }
    return (int32_t)(save - flow->saves->saves);
}

/** A row gets the focus: it is lit, as the system's list lights its focused row. */
static void on_row_focus_in(void *item_data, void *untraced, void *untraced_too, void *item)
{
    (void)untraced;
    (void)untraced_too;
    batch_flow *flow = batch_flow_open();
    db_row_data_focus_in(item_data, item);
    if (item == NULL)
    {
        return;
    }
    widget_set_part_style(item, ROW_FOCUS_SLOT, ROW_FOCUS_STYLE, ROW_FOCUS_STYLE_VALUE);
    widget_set_plugin_texture(item, "system_plugin", "tex_default_text_field_focus",
                              ROW_FOCUS_SLOT);
    if (flow != NULL && !flow->in_panel)
    {
        PhXmItem_BlinkStart(item, ROW_BLINK_MILLISECONDS);
    }
    else
    {
        PhXmItem_BlinkEnd(item, ROW_BLINK_MILLISECONDS);
    }
    const int32_t save = flow != NULL ? focused_save(flow, item_data, item) : -1;
    if (save >= 0)
    {
        select_row_info_focus_in(flow, save);
    }
}

/** A row loses the focus: its light goes. */
static void on_row_focus_out(void *item_data, void *untraced, void *untraced_too, void *item)
{
    (void)untraced;
    (void)untraced_too;
    if (item != NULL)
    {
        widget_set_texture(item, NULL, ROW_FOCUS_SLOT);
        PhXmItem_BlinkEnd(item, ROW_BLINK_END_MILLISECONDS);
    }
    batch_flow *flow = batch_flow_open();
    if (flow != NULL)
    {
        select_row_info_focus_out(flow);
    }
    db_row_data_focus_out(item_data, item);
}
/** O on the list. */
static void on_back(void *item_data, void *user, void *unused)
{
    (void)item_data;
    (void)unused;
    batch_flow *flow = batch_flow_live(user);
    if (flow != NULL)
    {
        batch_menu_back(flow);
    }
}

/**
 * Right on the list: OK has the input, as the system's Right gives it (0x20458 tries OK, then
 * Select All); Up goes on to Clear All and Select All from there.
 */
static void on_right(void *item_data, void *user, void *unused)
{
    (void)item_data;
    (void)unused;
    batch_flow *flow = batch_flow_live(user);
    if (flow == NULL)
    {
        return;
    }
    static const char *const kFirstFocused[] = {LIST_PAGE_OK, LIST_PAGE_SELECT_ALL};
    for (size_t i = 0; i < sizeof kFirstFocused / sizeof kFirstFocused[0]; ++i)
    {
        void *button = View_FindWidget(flow->view, kFirstFocused[i]);
        if (button != NULL)
        {
            widget_set_focus(button);
            flow->in_panel = 1;
            select_row_info_list_focus(flow);
            return;
        }
    }
}

/**
 * Focuses the row of the save the menu was opened on, as the system's page opens on it: it hands
 * explore_plugin "focus_segment_mrid 0 <that row's mrid>" as it opens its list (0x20ee4); the app's
 * rows have no mrid, so the row goes by its place, in the command explore_plugin focuses its own
 * dialogs' first row with (explore_plugin ELF 0x173ffc).
 */
static void focus_start_row(batch_flow *flow)
{
    if (flow->start_row >= flow->saves->count)
    {
        return;
    }
    char *command = flow->focus_command;
    const size_t length =
        csu_text_append(command, 0, sizeof flow->focus_command, FOCUS_ROW_COMMAND);
    if (csu_text_put_decimal(command, length, sizeof flow->focus_command, flow->start_row, 1) ==
            length ||
        !explore_command(command))
    {
        csu_log("start row not focused");
    }
}

/**
 * The selection list's address: an upload's query of its saves, or "xmb://localhost", the file of
 * the view of the saves to choose from, '#' and the view, as the view's file holds that view alone.
 * @return 0 when it does not fit, or an upload has no query
 */
static int set_list_address(batch_flow *flow)
{
    if (flow->kind == BATCH_UPLOAD_SELECTED)
    {
        return flow->source_query[0] != '\0';
    }
    char file[SAVE_BATCH_VIEW_FILE_BYTES];
    const size_t file_length = save_batch_view_file(flow->select_view, file, sizeof file);
    size_t length = csu_text_append(flow->uri, 0, sizeof flow->uri, CSU_XMB_URL_HOST);
    length = csu_text_append(flow->uri, length, sizeof flow->uri, file);
    length = csu_text_append(flow->uri, length, sizeof flow->uri, SELECT_URI_VIEW);
    length = csu_text_append(flow->uri, length, sizeof flow->uri, flow->select_view);
    const size_t whole = _sys_strlen(CSU_XMB_URL_HOST) + file_length +
                         _sys_strlen(SELECT_URI_VIEW) + _sys_strlen(flow->select_view);
    return file_length > 0 && length == whole;
}

int select_page_open(batch_flow *flow)
{
    flow->step = BATCH_STEP_SELECT;
    flow->in_panel = 0;
    if (!set_list_address(flow))
    {
        csu_log("selection list address too long");
        return 0;
    }
    const menu_label *prompt = flow->kind == BATCH_DELETE_SELECTED ? &kDeletePrompt : &kCopyPrompt;
    static const list_page_dialog_keys kKeys = {
        on_push, on_back, on_right, on_row_focus_in, on_row_focus_out, NULL, NULL};
    // The system's rows of the user's saves are built as ps3_savedata_plugin builds its own.
    static const list_page_dialog_keys kUserSavesKeys = {
        on_push, on_back, on_right, on_row_focus_in, on_row_focus_out, on_row_made, on_row_gone};
    const list_page_dialog_keys *keys =
        flow->kind == BATCH_UPLOAD_SELECTED ? &kUserSavesKeys : &kKeys;
    const char *const address[] = {flow->kind == BATCH_UPLOAD_SELECTED ? flow->source_query
                                                                       : flow->uri};
    if (!list_page_open_dialog(flow, BATCH_SELECT_DIALOG, LIST_DIALOG_SAVES, address, 1,
                               menu_text(prompt), keys))
    {
        csu_log("selection list not opened");
        return 0;
    }
    focus_start_row(flow);
    list_page_show_panel(flow->view, 1);
    list_page_show_counts(flow->view, flow->saves);
    // As the Saved Data Utility's Select All takes the saves its database lists for a copy; until
    // they are known, or when they cannot be, the saves the list has shown.
    // The database is asked of all the user's saves only (save_query.h): a group takes the saves
    // its list has shown, as a USB device's list does.
    if (flow->kind == BATCH_UPLOAD_SELECTED && flow->source.kind == DESTINATION_USER &&
        !upload_query_is_group(flow->source_query) && flow->query == NULL &&
        !flow->saves->query_known)
    {
        flow->query = save_query_start(user_lists_current_user());
    }
    return 1;
}

void select_page_resume(batch_flow *flow)
{
    flow->step = BATCH_STEP_SELECT;
    list_page_show_save(flow, NULL);
    list_page_show_dialog(flow, 1);
    list_page_show_panel(flow->view, 1);
    list_page_show_counts(flow->view, flow->saves);
    // A notice before the question may have cleared saves the user has (kept_saves.h).
    show_boxes(flow);
    select_page_back_to_list(flow);
    // The question's dialog takes the input back to its own page once its answer is handled.
    batch_question_refocus_list_dialog(flow);
}

void select_page_push_button(batch_flow *flow, void *button)
{
    const void *select_all = View_FindWidget(flow->view, LIST_PAGE_SELECT_ALL);
    if (button == select_all || button == View_FindWidget(flow->view, LIST_PAGE_CLEAR_ALL))
    {
        save_batch_select_all(flow->saves, button == select_all);
        show_boxes(flow);
        list_page_show_counts(flow->view, flow->saves);
        return;
    }
    uint32_t kilobytes = 0;
    if (button == View_FindWidget(flow->view, LIST_PAGE_OK) &&
        save_batch_selected(flow->saves, &kilobytes) > 0)
    {
        batch_menu_selection_done(flow);
    }
}

void select_page_back_to_list(batch_flow *flow)
{
    void *list = list_page_dialog_list(flow);
    if (list != NULL)
    {
        PhWidget_SetFocus(list, NULL, WIDGET_FOCUS_MODE);
        flow->in_panel = 0;
        select_row_info_list_focus(flow);
    }
}

int select_page_row_selected(const batch_flow *flow, uint32_t row, const void *item)
{
    const batch_save *save = save_of_row(flow, row, item);
    return save == NULL || save->locked ? -1 : save->selected;
}

void select_page_note_query(batch_flow *flow)
{
    if (flow->query == NULL || save_query_state_of(flow->query) == SAVE_QUERY_RUNNING)
    {
        return;
    }
    if (save_query_state_of(flow->query) == SAVE_QUERY_ANSWERED)
    {
        uint32_t count = 0;
        queried_save *saves = save_query_saves(flow->query, &count);
        save_batch_place_query(flow->saves, saves, count);
        save_batch_note_query(flow->saves, saves, count);
    }
    select_page_end_query(flow);
}

void select_page_end_query(batch_flow *flow)
{
    // Without waiting: one not let go stays named in CSU_QUERY_OPEN, which the next query or the
    // module's stop takes up again.
    if (flow->query != NULL)
    {
        save_query_end(flow->query, 0);
        flow->query = NULL;
    }
}

void select_page_note_rows(batch_flow *flow, const void *list)
{
    if (flow->kind == BATCH_UPLOAD_SELECTED &&
        select_made_rows_note_list(flow->saves, xmb_list_item_count(list)))
    {
        list_page_show_counts(flow->view, flow->saves);
    }
}

void select_page_rows_made(const batch_flow *flow, void *list, uint32_t *first, uint32_t *end)
{
    *first = 0;
    *end = list != NULL ? flow->saves->count : 0;
    if (list == NULL || flow->kind != BATCH_UPLOAD_SELECTED)
    {
        return;
    }
    // The system's rows are as many as its database has, which the batch need not match; the list
    // makes only those near its focus.
    const int32_t focused = xmb_list_focused_index(list);
    const uint32_t centre = focused > 0 ? (uint32_t)focused : 0;
    *first = centre > SELECT_ROWS_MADE ? centre - SELECT_ROWS_MADE : 0;
    *end = centre + SELECT_ROWS_MADE + 1;
}
