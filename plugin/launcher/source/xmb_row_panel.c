// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * explore_plugin (4.88, ELF addresses; cited only, the code here checks none of them), as a save
 * row gets the focus (its savedata delegate, 0x11e93c): Home on the panel over 200 ms; the
 * sub-title and the detail on the panel's parts 3 and 2; the images cleared; Show over 200 ms. As
 * the row loses it (0x11e7d0): Hide over 100 ms. The rest before it starts is the XMB's own: 0.47
 * s, measured. As its options menu opens over the row (0x11c5f8): Menu over 200 ms, which moves the
 * panel aside, dimmed; as it closes, the row takes the focus again, which brings the panel back as
 * above. The row's own texts, its title and its stored time and size, are the app's (XmbLists).
 * explore_plugin's open list is found from its query's URL; the widget walk that finds the list's
 * widget runs only when the URL changes, and now and then.
 */
#include "xmb_row_panel.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/systime.h>

#include "app_cancel_hint.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "list_file_row_key.h"
#include "list_files.h"
#include "menu_view.h"
#include "option_guide.h"
#include "paf.h"
#include "panel_stop_rule.h"
#include "row_index_record.h"
#include "sys_prx_for_user.h"
#include "user_lists.h"
#include "vsh_plugins.h"
#include "vsh_types.h"
#include "vshmain_ext.h"
#include "xmb_focused_row.h"
#include "xmb_list.h"
#include "xmb_view.h"

/** The timer's id on its page ("csu" and 1); the hook's timer is 2 (sdu_hook.c). */
#define XMB_ROW_PANEL_TIMER 0x63737501
/**
 * @name The view and page the timer runs on
 * xmb_plugin's page, which stays while the XMB is up.
 * @{
 */
#define TIMER_VIEW VSH_XMB_PLUGIN
#define TIMER_PAGE VSH_XMB_PAGE
/** @} */
/** Three frames: the panel follows the focus within 50 ms. */
#define TICK_MILLISECONDS 50.0f
/** The system's rest of 0.47 s, less about half of the up to 50 ms the tick adds to it. */
#define SETTLE_MICROSECONDS 450000u
/**
 * @name The panel's animations
 * As explore_plugin's (the overview).
 * @{
 */
#define HOME_MILLISECONDS 200.0f
#define SHOW_MILLISECONDS 200.0f
#define HIDE_MILLISECONDS 100.0f
#define MENU_MILLISECONDS 200.0f
/** @} */
/** The list's widget is looked up anew every second, should explore_plugin rebuild it in place. */
#define LIST_LOOKUP_TICKS 20u

/**
 * Frees the kept texts. From the timer, or from the launcher's thread once no timer runs.
 * @param texts the kept texts, then none
 */
static void forget_texts(xmb_row_panel_kept_texts *texts)
{
    // Taken in one step: the timer's last call and the launcher's thread never both delete it.
    char *record = __atomic_exchange_n(&texts->record, NULL, __ATOMIC_SEQ_CST);
    if (record != NULL)
    {
        vsh_delete(record);
    }
    const xmb_row_panel_kept_texts none = {"", -1, 0, NULL, NULL, NULL};
    *texts = none;
}

void xmb_row_panel_init(xmb_row_panel *panel)
{
    const xmb_row_panel none = {NULL,
                                0,
                                0,
                                NULL,
                                {NULL, NULL},
                                {{NULL, NULL, 0, 0}, 0, 0},
                                {"", NULL, -1, 0, 0},
                                {"", -1, 0, NULL, NULL, NULL},
                                0,
                                0,
                                0,
                                0,
                                0,
                                0};
    *panel = none;
}

/**
 * Which of the app's lists the user is on.
 * @param url receives the list's URL; EXPLORE_URL_MAX bytes
 * @return LIST_FILE_NONE when none
 */
static enum list_file list_on(char *url)
{
    explore_url query;
    if (!explore_query_url(&query))
    {
        return LIST_FILE_NONE;
    }
    explore_url_copy(&query, url);
    size_t at = 0;
    size_t length = 0;
    return list_file_in_url(url, &at, &length);
}

/**
 * Which of the app's lists the user is on, while the save menu's view is not up.
 * @param url receives the list's URL; EXPLORE_URL_MAX bytes
 * @return LIST_FILE_NONE when none, or while the view is up
 */
static enum list_file app_list(char *url)
{
    return menu_view_loaded() ? LIST_FILE_NONE : list_on(url);
}

int xmb_row_panel_hides_other_labels(void)
{
    char url[EXPLORE_URL_MAX];
    return list_on(url) != LIST_FILE_NONE;
}

/**
 * Whether one of the app's lists holds saves: a game's folder, opened from its row ("#<view>.<row
 * key>") or of the games' file, or all saves in one list.
 * @param url the list's URL
 * @param file the list's file
 */
static int lists_saves(const char *url, enum list_file file)
{
    const char *view = url;
    while (*view != '\0' && *view != '#')
    {
        ++view;
    }
    while (*view != '\0' && *view != '.')
    {
        ++view;
    }
    if (*view == '.' || file == LIST_FILE_GAMES)
    {
        return 1;
    }
    if (file != LIST_FILE_SAVES)
    {
        return 0;
    }
    size_t at = 0;
    size_t length = 0;
    list_file_in_url(url, &at, &length);
    xmb_view shown = list_file_view(url + at, length);
    // The file of the list's own name holds the view the app wrote last, which it keeps.
    if (shown.group == XMB_VIEW_UNKNOWN)
    {
        shown = xmb_view_read();
    }
    return shown.group != XMB_VIEW_BY_TITLE;
}

/**
 * Asks for the option guide of a save row the focus moved to, or drops the one asked for when the
 * focus moved on within the app's lists, or the save menu's view came up. Leaving the app's lists
 * needs nothing: explore_plugin asks xmb_plugin anew for every row the focus moves to, its text or
 * an empty one, which takes the place of the one asked for here (measured); an empty text sent
 * then could drop the guide it asked for its own row.
 * @param panel the state, whose guided flag follows
 * @param save_row whether the focus is on a save row
 * @param on_app_lists whether the user is still on the app's lists or the save menu's view
 */
static void guide(xmb_row_panel *panel, int save_row, int on_app_lists)
{
    if (save_row || (panel->guided && on_app_lists))
    {
        option_guide_ask(save_row);
    }
    panel->guided = (uint8_t)save_row;
}

/**
 * Hides the panel, when it shows.
 * @param panel the state
 */
static void hide(xmb_row_panel *panel)
{
    if (panel->shown)
    {
        ContentInfo_Hide(panel->info, HIDE_MILLISECONDS, 0.0f);
        panel->shown = 0;
        panel->in_menu = 0;
    }
}

/**
 * When the row index of a list's folder was last written (st_mtime, seconds).
 * @param url the list's URL
 * @return 0 when it is not there
 */
static int64_t index_time(const char *url)
{
    char rows[USER_LISTS_ROWS_PATH_BYTES];
    CellFsStat status;
    return list_file_rows_path(url, rows, sizeof rows) > 0 && cellFsStat(rows, &status) == 0
               ? (int64_t)status.st_mtime
               : 0;
}

/**
 * Keeps the save texts of the focused row: the ones kept when they are of the same place and index,
 * else read anew, the list's file and the index once each, with the index's write time.
 * @param texts the kept texts; the record is on the VSH's heap (forget_texts frees it)
 * @param focused the list followed
 * @param item the focused row's PhXmItem
 * @return 1 when the texts are kept; 0 when the row is no save of the index
 */
static int read_texts(xmb_row_panel_kept_texts *texts, const xmb_row_panel_focused_list *focused,
                      void *item)
{
    const int32_t index = xmb_list_focused_index(focused->list);
    const int64_t written = index_time(focused->url);
    if (texts->record != NULL && texts->index == index && texts->index_time == written &&
        _sys_strcmp(texts->url, focused->url) == 0)
    {
        return 1;
    }
    forget_texts(texts);
    char *record = xmb_focused_row_find(focused->list, item);
    if (record == NULL)
    {
        return 0;
    }
    const char *fields[ROW_INDEX_RECORD_FIELDS_MAX];
    const int count = row_index_record_split(record, fields, ROW_INDEX_RECORD_FIELDS_MAX);
    if (fields[ROW_INDEX_RECORD_FIELD_KIND][0] != ROW_INDEX_RECORD_SAVE ||
        !row_index_record_valid(ROW_INDEX_RECORD_SAVE, count))
    {
        vsh_delete(record);
        return 0;
    }
    csu_text_append(texts->url, 0, sizeof texts->url, focused->url);
    texts->index = index;
    texts->index_time = written;
    texts->record = record;
    texts->subtitle = fields[ROW_INDEX_RECORD_FIELD_SUBTITLE];
    texts->detail = fields[ROW_INDEX_RECORD_FIELD_DETAIL];
    return 1;
}

/**
 * Shows the panel for the focused row, when it is one of the app's save rows; makes the panel when
 * first shown.
 * @param panel the state
 * @param item the focused row's PhXmItem
 */
static void show(xmb_row_panel *panel, void *item)
{
    if (panel->info == NULL)
    {
        panel->info = content_info_new(&panel->info_pages);
    }
    void *info = panel->info;
    if (info == NULL || !read_texts(&panel->texts, &panel->focused, item))
    {
        return;
    }
    ContentInfo_Home(info, HOME_MILLISECONDS, 0.0f);
    content_info_set_utf8(info, CONTENT_INFO_SUBTITLE_PART, panel->texts.subtitle);
    content_info_set_utf8(info, CONTENT_INFO_DETAIL_PART, panel->texts.detail);
    content_info_clear_images(info);
    ContentInfo_Show(info, SHOW_MILLISECONDS, 0.0f);
    panel->shown = 1;
}

/**
 * Follows the list the app's query names: its widget looked up as the URL changes and now and
 * then, and its rows read from its file then.
 * @param focused the list followed
 * @param url the query's URL now
 * @return whether the list's widget agrees with the query: the same as a tick ago, with as many
 *         rows as its file has; explore_plugin may be between the two in an animation
 */
static int follow_list(xmb_row_panel_focused_list *focused, const char *url)
{
    if (_sys_strcmp(url, focused->url) != 0 || ++focused->ticks >= LIST_LOOKUP_TICKS)
    {
        void *const list = xmb_focused_list();
        focused->steady = _sys_strcmp(url, focused->url) == 0 && list == focused->list;
        csu_text_append(focused->url, 0, sizeof focused->url, url);
        focused->list = list;
        focused->rows = list_file_row_key_count(url);
        focused->ticks = 0;
    }
    else
    {
        focused->steady = 1;
    }
    return focused->steady && focused->list != NULL &&
           xmb_list_item_count(focused->list) == focused->rows;
}

/**
 * Drops the list followed.
 * @param focused the list followed, then none
 */
static void forget_list(xmb_row_panel_focused_list *focused)
{
    focused->url[0] = '\0';
    focused->list = NULL;
    focused->steady = 0;
}

/**
 * The panel under the save menu: aside, dimmed, while its options menu alone is up over the row;
 * gone once one of its pages opens; back in its place as the menu closes without one. The focus
 * stays as it was under the menu.
 * @param panel the state
 * @return whether the menu has the panel, so the focus is not followed
 */
static int follow_menu(xmb_row_panel *panel)
{
    if (!menu_view_loaded())
    {
        if (panel->in_menu)
        {
            // As the row takes the focus back: the panel, the other rows' texts and the guide as
            // the row first had them.
            ContentInfo_Home(panel->info, HOME_MILLISECONDS, 0.0f);
            ContentInfo_Show(panel->info, SHOW_MILLISECONDS, 0.0f);
            panel->in_menu = 0;
            if (panel->focused.list != NULL)
            {
                PhXmList_SetOtherLabelAlpha(panel->focused.list, 0.0f, 0.0f, 0.0f);
            }
            guide(panel, 1, 1);
            return 1;
        }
        return 0;
    }
    if (menu_view_page_open())
    {
        hide(panel);
        return 0;
    }
    if (panel->shown && !panel->in_menu)
    {
        ContentInfo_Menu(panel->info, MENU_MILLISECONDS, 0.0f);
        panel->in_menu = 1;
        guide(panel, 0, 1);
    }
    return panel->in_menu;
}

/**
 * In paf's job, the timer's last call: deletes the panel and the kept texts, stops the timer, and
 * the cancel hint's too, which runs in paf's job as well: none of them is in a call now.
 * @param panel the state; stopped is set
 */
static void stop(xmb_row_panel *panel)
{
    app_cancel_hint_stop();
    forget_texts(&panel->texts);
    if (panel->info != NULL)
    {
        content_info_delete(panel->info, content_info_pages_kept(&panel->info_pages));
        panel->info = NULL;
    }
    // Stopped before the kill, so the thread never arms the timer again during this last call.
    panel->stopped = 1;
    PhHandler_KillTimerCB(panel->armed_page, XMB_ROW_PANEL_TIMER);
}

/**
 * From the launcher's thread, once the timer's page went: deletes the panel when its own pages went
 * too, which took its widgets. On pages still there its widgets live in paf's job, which alone may
 * delete them: the panel is left then, until the restart.
 * @param panel the state
 */
static void forget_info(xmb_row_panel *panel)
{
    void *info = __atomic_exchange_n(&panel->info, NULL, __ATOMIC_SEQ_CST);
    if (info == NULL)
    {
        return;
    }
    if (content_info_pages_kept(&panel->info_pages))
    {
        csu_log("info panel left: its pages are still there");
        return;
    }
    content_info_delete(info, 0);
}

/**
 * The timer's callback, in paf's job (paf_timer_callback): follows the focus.
 * @param page the page the timer is on
 * @param untraced unused
 * @param untraced_too unused
 * @param data the state
 */
static void on_tick(void *page, void *untraced, void *untraced_too, void *data)
{
    (void)untraced;
    (void)untraced_too;
    xmb_row_panel *panel = (xmb_row_panel *)data;
    if (panel->stopping)
    {
        stop(panel);
        return;
    }
    // The page may outlive the game, and the next arming starts the state anew: what shows goes
    // now.
    if (panel->game_in_front)
    {
        hide(panel);
        PhHandler_KillTimerCB(page, XMB_ROW_PANEL_TIMER);
        return;
    }
    // The first tick of a new arming: what the state followed was on the page before. The panel
    // stays, and the launcher thread's words are left to it.
    if (panel->started_arming != panel->armings)
    {
        xmb_row_panel fresh;
        xmb_row_panel_init(&fresh);
        forget_texts(&panel->texts);
        panel->focus = fresh.focus;
        panel->focused = fresh.focused;
        panel->texts = fresh.texts;
        panel->shown = fresh.shown;
        panel->in_menu = fresh.in_menu;
        panel->guided = fresh.guided;
        panel->started_arming = panel->armings;
    }
    // A rebuilt or gone page took the panel's widgets with it: they are not hidden or deleted.
    if (panel->info != NULL && !content_info_pages_kept(&panel->info_pages))
    {
        content_info_delete(panel->info, 0);
        panel->info = NULL;
        panel->shown = 0;
        panel->in_menu = 0;
    }
    if (follow_menu(panel))
    {
        return;
    }
    char url[EXPLORE_URL_MAX];
    const enum list_file file = app_list(url);
    focus_place place = {NULL, NULL, 0, 0};
    if (file != LIST_FILE_NONE)
    {
        // As the system's save lists: no texts but the focused row's, from the list's first tick
        // on, and for each row the list makes as it fills, not only once the focus rests.
        void *shown = xmb_focused_list();
        if (shown != NULL)
        {
            PhXmList_SetOtherLabelAlpha(shown, 0.0f, 0.0f, 0.0f);
        }
        if (!follow_list(&panel->focused, url))
        {
            return;
        }
        void *list = panel->focused.list;
        place.list = list;
        place.index = xmb_list_focused_index(list);
        place.rows = xmb_list_item_count(list);
        place.item = xmb_list_item(list, place.index);
    }
    else
    {
        forget_list(&panel->focused);
    }
    switch (
        focus_settle_step(&panel->focus, &place, (uint64_t)sysGetSystemTime(), SETTLE_MICROSECONDS))
    {
    case FOCUS_MOVED:
        hide(panel);
        guide(panel, place.item != NULL && lists_saves(url, file),
              file != LIST_FILE_NONE || menu_view_loaded());
        break;
    case FOCUS_SETTLED:
        show(panel, (void *)place.item);
        break;
    default:
        break;
    }
}

void xmb_row_panel_round(xmb_row_panel *panel)
{
    const int view = View_Find(TIMER_VIEW);
    void *page = view != 0 ? View_PageRoot(view, TIMER_PAGE) : NULL;
    // The page keeps the timer while it lives; a page made anew, even where the old one was, has
    // none.
    if (page == NULL ||
        (page == panel->armed_page && PhHandler_IsTimerCB(page, XMB_ROW_PANEL_TIMER)))
    {
        return;
    }
    // A new page: the old one's timer went with it; the new one starts the state anew.
    panel->armed_page = page;
    ++panel->armings;
    PhHandler_SetIntervalCB(page, XMB_ROW_PANEL_TIMER, on_tick, panel, TICK_MILLISECONDS);
}

void xmb_row_panel_game_in_front(xmb_row_panel *panel, int in_front)
{
    panel->game_in_front = (uint8_t)in_front;
}

int xmb_row_panel_stop(xmb_row_panel *panel)
{
    panel->stopping = 1;
    const int view = View_Find(TIMER_VIEW);
    void *page = view != 0 ? View_PageRoot(view, TIMER_PAGE) : NULL;
    const int same_page = page != NULL && page == panel->armed_page;
    switch (panel_stop_rule(same_page, same_page && PhHandler_IsTimerCB(page, XMB_ROW_PANEL_TIMER),
                            panel->stopped))
    {
    case PANEL_STOP_DONE:
        if (!same_page)
        {
            // The state is the thread's alone now.
            forget_texts(&panel->texts);
            forget_info(panel);
        }
        return 1;
    case PANEL_STOP_ARM_AGAIN:
        // Its first call is the last one, which runs again harmlessly should it have run already.
        PhHandler_SetIntervalCB(page, XMB_ROW_PANEL_TIMER, on_tick, panel, TICK_MILLISECONDS);
        if (panel->stopped)
        {
            PhHandler_KillTimerCB(page, XMB_ROW_PANEL_TIMER);
        }
        return 0;
    default:
        return 0;
    }
}
