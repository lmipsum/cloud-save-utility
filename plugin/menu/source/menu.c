// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The module of the save menu's plugin view, which paf loads with csu_menu.rco when the launcher
 * asks for it. module_start registers the module's interface 1 with paf (paf.h,
 * Module_SetInterface); its init binds the RCO's "native:/Csu::*" events to the handlers here,
 * which paf calls in its job, and sets the view's own interface (menu_interface.h).
 *
 * The handlers follow explore_plugin's Menu handlers, whose addresses below are ELF addresses of
 * its sprx (relocated when loaded); their firmware is not recorded.
 *
 * The module's only segment is read-only once loaded, so nothing here writes to a global; what
 * the menu acts on is read from the launcher's target as each event needs it.
 */

#include <stddef.h>
#include <stdint.h>
#include <sys/prx.h>
#include <sys/prx_module.h>

#include "batch_flow.h"
#include "batch_menu.h"
#include "batch_question.h"
#include "cloud_menu.h"
#include "conflict_page.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "game_menu.h"
#include "kept_notice.h"
#include "local_menu.h"
#include "menu_finish.h"
#include "menu_interface.h"
#include "menu_row_labels.h"
#include "menu_rows.h"
#include "menu_target.h"
#include "option_menu_close.h"
#include "paf.h"
#include "save_menu.h"
#include "save_query.h"
#include "select_page.h"
#include "submenu.h"
#include "view_choice.h"

/** The event's offset of the row a cbScrollIn brings in, as explore_plugin's Menu reads it. */
#define EVENT_ROW 0xc
/** The event's offset of its flags byte. */
#define EVENT_FLAGS 8
/** The flag of an event that explore_plugin's Menu and Info handlers take no action on. */
#define EVENT_FLAG_IGNORED 1

/** paf::EventFunctionEntry: a handler for an RCO event; a NULL name ends a table. */
typedef struct
{
    const char *name; ///< The event's name, without "native:/".
    void (*handler)(void *widget, void *event, void *data); ///< Called in paf's job.
    uint32_t zero; ///< Always 0 here; its meaning is not known.
} vsh_event_entry;

/** Whether an event is one explore_plugin's Menu and Info handlers ignore. */
static int event_ignored(const void *event)
{
    return event != NULL &&
           (*(const uint8_t *)((uintptr_t)event + EVENT_FLAGS) & EVENT_FLAG_IGNORED) != 0;
}

/** The menu's context from the launcher's target; 0 when the target is gone. */
static int read_context(menu_head *context)
{
    if (!menu_target_peek(context))
    {
        csu_log("no menu context");
        return 0;
    }
    return 1;
}

/** The section of the open submenu, by the first level's upper row it belongs to. */
static enum menu_section open_section(const menu_head *context)
{
    return menu_row_at(context, MENU_LIST_UPPER, submenu_parent_row()).section;
}

/** An action's row on the first level: the menu goes, and the row's save or game acts. */
static void push_action(int view, enum menu_action action)
{
    menu_target target;
    if (action == MENU_ACTIONS || !menu_target_read(&target))
    {
        csu_log(action == MENU_ACTIONS ? "no action for row" : "menu target not read");
        menu_close_menu(view, MENU_END_CLOSE);
        return;
    }
    // The view stays for a page, which ends the menu itself when it closes.
    option_menu_close(view);
    const enum menu_end end =
        target.head.kind == ROW_INDEX_RECORD_SAVE   ? save_menu_run(view, action, &target)
        : target.head.kind == ROW_INDEX_RECORD_GAME ? game_menu_run(view, action, &target)
                                                    : cloud_menu_run(view, action, &target);
    menu_target_free(&target);
    menu_end_closed(end);
}

/**
 * A submenu's row: its choice is kept for the app, and the list switches to it as the menu goes.
 * The switch is asked for even when the choice is the one kept, as the list may show another
 * view; the launcher leaves a list that shows the choice already as it is.
 */
static void push_choice(int view, const menu_head *context, uint32_t row)
{
    const int kept = view_choice_take(open_section(context), context, row);
    menu_close_menu(view, kept ? MENU_END_SWITCH_LIST : MENU_END_CLOSE);
}

/**
 * X on a row. First level: a section's row opens its submenu, an action's row has the row's save
 * or game act. A submenu's row: its choice is taken, and the menu closes.
 */
static void on_push(void *widget, void *event, void *data)
{
    (void)data;
    uint32_t level = 0;
    int upper = 0;
    menu_head context;
    const int view = View_Find(CSU_MENU_VIEW);
    if (widget == NULL || view == 0 || event_ignored(event) ||
        !submenu_list_place(widget, &level, &upper))
    {
        return;
    }
    const uint32_t row = submenu_selected_row(widget);
    if (!read_context(&context))
    {
        menu_close_menu(view, MENU_END_CLOSE);
    }
    else if (level > 0)
    {
        push_choice(view, &context, row);
    }
    else
    {
        const menu_row pushed =
            menu_row_at(&context, upper ? MENU_LIST_UPPER : MENU_LIST_LOWER, row);
        if (pushed.section != MENU_SECTIONS)
        {
            submenu_open(view, pushed.section, &context);
        }
        else
        {
            push_action(view, pushed.action);
        }
    }
}

/** O (explore_plugin's Menu::cbCancel at 0x5ead4): closes a submenu, else the menu. */
static void on_cancel(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    const int view = View_Find(CSU_MENU_VIEW);
    if (view == 0 || event_ignored(event))
    {
        return;
    }
    const uint32_t level = submenu_level();
    if (level > 0)
    {
        submenu_close(view, level);
        return;
    }
    menu_close_menu(view, MENU_END_CLOSE);
}

/** Left (Menu::cbFocusLeft, 0x5eb60): closes a submenu, as O does; nothing on the first level. */
static void on_focus_left(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    const int view = View_Find(CSU_MENU_VIEW);
    const uint32_t level = submenu_level();
    if (view != 0 && !event_ignored(event) && level > 0)
    {
        submenu_close(view, level);
    }
}

/** Right (Menu::cbFocusRight, 0x5eb3c): on a first-level section's row, opens its submenu, as X. */
static void on_focus_right(void *widget, void *event, void *data)
{
    (void)data;
    uint32_t level = 0;
    int upper = 0;
    menu_head context;
    const int view = View_Find(CSU_MENU_VIEW);
    if (widget != NULL && view != 0 && !event_ignored(event) &&
        submenu_list_place(widget, &level, &upper) && level == 0 && upper && read_context(&context))
    {
        const menu_row row = menu_row_at(&context, MENU_LIST_UPPER, submenu_selected_row(widget));
        if (row.section != MENU_SECTIONS)
        {
            submenu_open(view, row.section, &context);
        }
    }
}

/**
 * Up past the lower list's first row (Menu::cbFocusUp, 0x5e190): into the upper list, on its
 * last row, the one next to the lower list.
 */
static void on_focus_up(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    menu_head context;
    if (event_ignored(event) || !read_context(&context))
    {
        return;
    }
    const uint32_t level = submenu_level();
    const int count = level > 0 ? menu_choice_count(open_section(&context))
                                : menu_row_count(&context, MENU_LIST_UPPER);
    if (count > 0)
    {
        submenu_focus(level, SUBMENU_UPPER_LIST, count - 1);
    }
}

/** Down past the upper list's last row (Menu::cbFocusDown, 0x5e240): into the lower list. */
static void on_focus_down(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    menu_head context;
    // A submenu's lower list has no rows.
    if (!event_ignored(event) && submenu_level() == 0 && read_context(&context) &&
        menu_row_count(&context, MENU_LIST_LOWER) > 0)
    {
        submenu_focus(0, SUBMENU_LOWER_LIST, 0);
    }
}

/** A row scrolls into a list: it gets its label, of its level, list and submenu. */
static void on_scroll_in(void *widget, void *event, void *data)
{
    (void)data;
    uint32_t level = 0;
    int upper = 0;
    menu_head context;
    if (widget != NULL && event != NULL && submenu_list_place(widget, &level, &upper) &&
        read_context(&context))
    {
        const enum menu_section section = level > 0 ? open_section(&context) : MENU_SECTIONS;
        menu_row_labels_set(widget, level, upper, section, &context,
                            *(const uint32_t *)((uintptr_t)event + EVENT_ROW));
    }
}

/** O on the information page: closes it and ends the menu. */
static void on_info_cancel(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    const int view = View_Find(CSU_MENU_VIEW);
    if (view != 0 && !event_ignored(event))
    {
        menu_close_pages(view, MENU_PAGES_INFO, MENU_END_CLOSE);
    }
}

/** O on the delete page: a notice shown there goes (kept_notice_back). */
static void on_question_cancel(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    const int view = View_Find(CSU_MENU_VIEW);
    if (view != 0 && !event_ignored(event))
    {
        kept_notice_back(view);
    }
}

/** The open batch, when it shows a page of a step; NULL otherwise. */
static batch_flow *batch_at(enum batch_step step, const void *event)
{
    batch_flow *flow = event_ignored(event) ? NULL : batch_flow_open();
    return flow != NULL && flow->step == step ? flow : NULL;
}

/** X on a button of the selection page's panel. */
static void on_select_push(void *widget, void *event, void *data)
{
    (void)data;
    batch_flow *flow = batch_at(BATCH_STEP_SELECT, event);
    if (flow != NULL && widget != NULL)
    {
        select_page_push_button(flow, widget);
    }
}

/** Left on the panel: the list has the input again. */
static void on_select_leave_panel(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    batch_flow *flow = batch_at(BATCH_STEP_SELECT, event);
    if (flow != NULL && flow->in_panel)
    {
        select_page_back_to_list(flow);
    }
}

/**
 * O on the list page: while the selection's panel has the input, the selection ends, as the
 * system's page (page_plugin_selection's OnCancelPageSelection) ends it from any of its buttons;
 * while a notice shows beside a save, which has no answer of its own, the notice goes.
 */
static void on_select_cancel(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    batch_flow *flow = batch_at(BATCH_STEP_SELECT, event);
    if (flow != NULL && flow->in_panel)
    {
        batch_menu_back(flow);
        return;
    }
    flow = batch_at(BATCH_STEP_QUESTION, event);
    if (flow != NULL)
    {
        batch_question_back(flow);
    }
}

/** X on a button of the conflict page. */
static void on_conflict_push(void *widget, void *event, void *data)
{
    (void)data;
    batch_flow *flow = batch_at(BATCH_STEP_CONFLICT, event);
    if (flow != NULL && widget != NULL)
    {
        conflict_page_push(flow, widget);
    }
}

/** A button of the conflict page gets the focus. */
static void on_conflict_focus_in(void *widget, void *event, void *data)
{
    (void)event;
    (void)data;
    if (widget != NULL)
    {
        conflict_page_focus(widget, 1);
    }
}

/** A button of the conflict page loses the focus. */
static void on_conflict_focus_out(void *widget, void *event, void *data)
{
    (void)event;
    (void)data;
    if (widget != NULL)
    {
        conflict_page_focus(widget, 0);
    }
}

/** Down on the conflict page's OK: the focus moves on only to a shown "Apply to All". */
static void on_conflict_focus_down(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    batch_flow *flow = batch_at(BATCH_STEP_CONFLICT, event);
    if (flow != NULL)
    {
        conflict_page_focus_down(flow);
    }
}

/** Up on the conflict page's Do Not Save: the focus moves on only to a shown Overwrite and Save. */
static void on_conflict_focus_up(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    batch_flow *flow = batch_at(BATCH_STEP_CONFLICT, event);
    if (flow != NULL)
    {
        conflict_page_focus_up(flow);
    }
}

/** O on the conflict page. */
static void on_conflict_cancel(void *widget, void *event, void *data)
{
    (void)widget;
    (void)data;
    batch_flow *flow = batch_at(BATCH_STEP_CONFLICT, event);
    if (flow != NULL)
    {
        batch_menu_ask_cancel(flow);
    }
}

/** The pages' other events, which paf and the option menu handle themselves. */
static void on_other_event(void *widget, void *event, void *data)
{
    (void)widget;
    (void)event;
    (void)data;
}

/** The pages' events by name, as View_SetEventHandler takes them. */
static const vsh_event_entry kEvents[] = {
    {"Csu::cbPush", on_push, 0},
    {"Csu::cbCancel", on_cancel, 0},
    {"Csu::cbContextMenu", on_other_event, 0},
    {"Csu::cbFocusLeft", on_focus_left, 0},
    {"Csu::cbFocusRight", on_focus_right, 0},
    {"Csu::cbFocusUp", on_focus_up, 0},
    {"Csu::cbFocusDown", on_focus_down, 0},
    {"Csu::cbScrollIn", on_scroll_in, 0},
    {"Csu::cbScrollOut", on_other_event, 0},
    {"Csu::cbInfoInit", on_other_event, 0},
    {"Csu::cbInfoActivate", on_other_event, 0},
    {"Csu::cbInfoCancel", on_info_cancel, 0},
    {"Csu::cbQuestionCancel", on_question_cancel, 0},
    // The selection and the chooser are explore_plugin's list dialog, which takes their rows' keys
    // itself; the selection's panel and the conflict page are the view's.
    {"Csu::cbSelectPush", on_select_push, 0},
    {"Csu::cbSelectLeft", on_select_leave_panel, 0},
    {"Csu::cbListCancel", on_select_cancel, 0},
    {"Csu::cbConflictPush", on_conflict_push, 0},
    {"Csu::cbConflictFocusIn", on_conflict_focus_in, 0},
    {"Csu::cbConflictFocusOut", on_conflict_focus_out, 0},
    {"Csu::cbConflictFocusUp", on_conflict_focus_up, 0},
    {"Csu::cbConflictFocusDown", on_conflict_focus_down, 0},
    {"Csu::cbConflictCancel", on_conflict_cancel, 0},
    {NULL, NULL, 0},
};

/**
 * The view's own interface's entry (menu_interface_open), in paf's job. The launcher loaded the
 * view for the app's Copy or Copy Multiple in the Options menu of a save of the system's Saved Data
 * Utility; that menu has closed, and the launcher saved the XMB's state. The page's flow ends the
 * menu itself.
 * @param view the save menu's view
 * @return 1 always: the view has taken the request over, also when the target could not be read
 */
static int open_local(int view)
{
    menu_target target;
    if (!menu_target_read(&target) || target.head.kind != ROW_INDEX_RECORD_LOCAL)
    {
        csu_log("no target of a save of the console's own");
        menu_target_free(&target);
        menu_end_closed(MENU_END_CLOSE);
        return 1;
    }
    const enum menu_end end = local_menu_run(view, &target);
    menu_target_free(&target);
    menu_end_closed(end);
    return 1;
}

/** The view's own interface (menu_interface.h), which the launcher gets from the view by its id. */
static const void *const kMenuInterface[MENU_INTERFACE_ENTRIES] = {
    (const void *)open_local,
};

/** Interface 1's init: paf calls it with the new view once the module is started. */
static void view_init(int view)
{
    View_SetEventHandler(view, kEvents);
    View_SetInterface(view, MENU_INTERFACE_ID, kMenuInterface);
}

static int view_start(void)
{
    return 0;
}

static int view_stop(void)
{
    return 0;
}

static void view_exit(void) {}

/** The module's interface 1, as paf.h's Module_SetInterface describes it. */
static const void *const kInterface[] = {
    (const void *)view_init,
    (const void *)view_start,
    (const void *)view_stop,
    (const void *)view_exit,
};

/**
 * Starts the module: registers its interface 1 with paf, which then calls view_init.
 *
 * paf calls it through Module::Start as it loads the module for the view the launcher asked for,
 * in the job it loads views in (View_LoadAsync). xmb_plugin and xai_plugin hand the paf::Module
 * straight to Module::SetInterface as well.
 * @param args the bytes at argp: 4, the paf::Module
 * @param argp points to the paf::Module
 * @return SYS_PRX_RESIDENT always, so that the module stays loaded with its view
 */
int module_start(size_t args, void *argp)
{
    const int module = (args >= 4 && argp != NULL) ? *(const int *)argp : 0;
    // Without the paf::Module the view gets no interface; the module stays, as paf holds it.
    if (module != 0)
    {
        Module_SetInterface(module, 1, kInterface);
    }
    return SYS_PRX_RESIDENT;
}

/**
 * Stops the module as paf unloads its view. The module's code goes with the stop, and a query's
 * worker runs that code, so the worker is waited for first, a bounded time, whichever way its flow
 * ended (save_query.h).
 * @param args unused
 * @param argp unused
 * @return SYS_PRX_STOP_OK once no worker is left; SYS_PRX_STOP_FAIL while one still runs, which
 *         asks for the module to be kept rather than its code going under the worker. The query's
 *         address then stays kept for the next query or stop.
 */
int module_stop(size_t args, void *argp)
{
    (void)args;
    (void)argp;
    return save_query_stop() ? SYS_PRX_STOP_OK : SYS_PRX_STOP_FAIL;
}
