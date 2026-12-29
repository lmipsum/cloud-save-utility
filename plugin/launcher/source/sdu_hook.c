// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The hook's timer, and which of its parts runs where: the Options menu's and segments' hook
 * (sdu_options_hook.h) in the lists of the app's Local Storage folder, the refocus after the menu
 * (sdu_refocus.h) there too, and the look of the app's rows (xmb_row_look_hook.h) in the app's own
 * lists. The walks follow only pointers explore_plugin's own code follows: the manager's entries
 * (explore_entry.h), an entry's categories, a category's lists at +0x3c, and their items
 * (explore_items.h).
 */
#include "sdu_hook.h"

#include <stddef.h>
#include <stdint.h>

#include "csu_log.h"
#include "explore_entry.h"
#include "explore_query.h"
#include "paf.h"
#include "sdu_hook_state.h"
#include "sdu_menu.h"
#include "sdu_options_hook.h"
#include "sdu_refocus.h"
#include "vsh_memory.h"
#include "vsh_plugins.h"
#include "vsh_types.h"
#include "xmb_row_look_hook.h"

/** The timer's id on its page ("csu" and 2); the info panel's timer is 1 (xmb_row_panel.c). */
#define HOOK_TIMER 0x63737502
/**
 * @name The view and page the timer runs on
 * xmb_plugin's page, which stays while the XMB is up.
 * @{
 */
#define TIMER_VIEW VSH_XMB_PLUGIN
#define TIMER_PAGE VSH_XMB_PAGE
/** @} */
/** Three frames: a list's new rows are hooked before Triangle can reach them, as a rule. */
#define TICK_MILLISECONDS 50.0f
/** Quiet looks in a row before the launcher's thread releases the hook itself (sdu_hook_round). */
#define SDU_HOOK_QUIET_ROUNDS 2

/**
 * Whether explore_plugin as loaded now has the option menu's word as traced; also records in the
 * hook which parts of it are as traced. The checks run once per load address. In paf's job.
 * @param hook the hook, whose checked_delta, menu_open and *_traced members are set
 * @param delta explore_data_delta's, not 0
 * @return 1 when the option menu's word is as traced, else 0
 */
static int as_traced(sdu_hook *hook, uint32_t delta)
{
    if (hook->checked_delta != delta)
    {
        hook->checked_delta = delta;
        hook->menu_open = sdu_options_hook_menu_open(delta);
        hook->sdu_traced = hook->menu_open != 0 && sdu_options_hook_check(hook, delta);
        hook->refocus_traced = hook->sdu_traced && sdu_refocus_as_traced(hook, delta);
        hook->rows_traced = hook->menu_open != 0 && xmb_row_look_hook_check_rows(hook, delta);
        hook->folders_traced = hook->menu_open != 0 && xmb_row_look_hook_check_folders(hook, delta);
        if (!hook->sdu_traced)
        {
            csu_log("explore_plugin's saved data utility not as traced: not hooked");
        }
        else if (!hook->refocus_traced)
        {
            csu_log("explore_plugin's save focus-in not as traced: rows not refocused");
        }
        if (!hook->rows_traced)
        {
            csu_log("explore_plugin's module items not as traced: the app's rows not hooked");
        }
        if (!hook->folders_traced)
        {
            csu_log("explore_plugin's folder items not as traced: the app's folders not hooked");
        }
    }
    return hook->menu_open != 0;
}

/**
 * Restores every hooked pointer in every open list of explore_plugin's. In paf's job.
 * @param hook the hook
 * @param delta explore_data_delta's, not 0
 */
static void restore_all(const sdu_hook *hook, uint32_t delta)
{
    uint32_t entries[EXPLORE_ENTRIES_MAX];
    const int entry_count = explore_entries(entries, EXPLORE_ENTRIES_MAX);
    for (int e = 0; e < entry_count; ++e)
    {
        uint32_t categories = 0;
        const int category_count = explore_heap_vector(entries[e] + EXPLORE_ENTRY_CATEGORIES, 4,
                                                       EXPLORE_VECTOR_MAX, &categories);
        for (int c = 0; c < category_count; ++c)
        {
            const uint32_t category = memory_word(categories + 4u * (uint32_t)c);
            uint32_t lists = 0;
            const int list_count = explore_in_heap(category)
                                       ? explore_heap_vector(category + EXPLORE_CATEGORY_LISTS, 4,
                                                             EXPLORE_VECTOR_MAX, &lists)
                                       : -1;
            for (int l = 0; l < list_count; ++l)
            {
                const uint32_t list = memory_word(lists + 4u * (uint32_t)l);
                sdu_options_hook_walk(hook, list, delta, SDU_OPTIONS_RESTORE);
                xmb_row_look_hook_restore(hook, list);
            }
        }
    }
}

/**
 * What a folder level is to the hook, by its lists: the app's folder row's when one of them is its
 * list, another XMB list's when one is another XMB list, else one of explore_plugin's queries.
 * @param from_end the level, counted from the current one (0) upwards
 * @return SDU_MENU_LIST_OTHER also when the level has no lists
 */
static enum sdu_menu_list level_of(int from_end)
{
    uint32_t lists[EXPLORE_LISTS_MAX];
    const int count = explore_query_level_lists(from_end, lists, EXPLORE_LISTS_MAX);
    if (count <= 0)
    {
        return SDU_MENU_LIST_OTHER;
    }
    enum sdu_menu_list level = SDU_MENU_LIST_QUERY;
    char url[EXPLORE_URL_MAX];
    for (int l = 0; l < count && level != SDU_MENU_LIST_INSTANCE; ++l)
    {
        const enum sdu_menu_list list = explore_query_list_text(lists[l], url, sizeof url)
                                            ? sdu_menu_list_of(url)
                                            : SDU_MENU_LIST_QUERY;
        if (list != SDU_MENU_LIST_QUERY)
        {
            level = list;
        }
    }
    return level;
}

/** Whether the current level is inside the app's instance: its nearest XMB level above is ours. */
static int inside_instance(void)
{
    for (int from_end = 1; from_end < EXPLORE_LISTS_MAX; ++from_end)
    {
        const enum sdu_menu_list level = level_of(from_end);
        if (level != SDU_MENU_LIST_QUERY)
        {
            return level == SDU_MENU_LIST_INSTANCE;
        }
    }
    return 0;
}

/**
 * Hooks the new objects of the current level's lists, where they are the instance's: the segments
 * on the app's folder row's own level, the save delegates' options on a level inside it.
 * @param hook the hook
 * @param delta explore_data_delta's, not 0
 * @param current what the current level is (level_of(0))
 */
static void hook_instance(const sdu_hook *hook, uint32_t delta, enum sdu_menu_list current)
{
    enum sdu_options_walk walk = SDU_OPTIONS_HOOK_SEGMENTS;
    if (current == SDU_MENU_LIST_QUERY && inside_instance())
    {
        walk = SDU_OPTIONS_HOOK_OPTIONS;
    }
    else if (current != SDU_MENU_LIST_INSTANCE)
    {
        return;
    }
    uint32_t lists[EXPLORE_LISTS_MAX];
    const int count = explore_query_level_lists(0, lists, EXPLORE_LISTS_MAX);
    for (int l = 0; l < count; ++l)
    {
        sdu_options_hook_walk(hook, lists[l], delta, walk);
    }
}

/**
 * Takes the hook away: the pointers explore_plugin's lists still hold back to the originals, the
 * copies' slots back to the originals' for any object no list reaches any more, and the timer.
 * The app's rows keep the look they were given until explore_plugin lays them out anew. In paf's
 * job.
 * @param hook the hook; released is set
 * @param delta explore_plugin's data delta; 0 when it is gone or not as traced, and nothing is
 *        reachable
 */
static void release(sdu_hook *hook, uint32_t delta)
{
    if (delta != 0)
    {
        restore_all(hook, delta);
    }
    vtable_hook_restore(&hook->option);
    vtable_hook_restore(&hook->segment);
    vtable_hook_restore(&hook->row);
    vtable_hook_restore(&hook->folder);
    // Released first: a timer the launcher's thread arms meanwhile then stops itself (on_tick).
    hook->released = 1;
    PhHandler_KillTimerCB(hook->armed_page, HOOK_TIMER);
}

/** A round of the timer, in paf's job: hooks new objects, or takes the hook away. */
static void round_of(sdu_hook *hook)
{
    const uint32_t delta = explore_data_delta();
    // Without explore_plugin, or as not traced, nothing is hooked.
    const int traced = delta != 0 && as_traced(hook, delta);
    // An open menu counted its rows with the hook or without: it stays so until it closes.
    if (traced && memory_word(hook->menu_open) != 0)
    {
        return;
    }
    if (hook->releasing)
    {
        release(hook, traced ? delta : 0);
        return;
    }
    if (!traced || (!hook->sdu_traced && !hook->rows_traced && !hook->folders_traced))
    {
        return;
    }
    const enum sdu_menu_list current = level_of(0);
    if (hook->sdu_traced)
    {
        sdu_refocus_round(hook, delta);
        hook_instance(hook, delta, current);
    }
    if ((hook->rows_traced || hook->folders_traced) && current == SDU_MENU_LIST_OTHER)
    {
        xmb_row_look_hook_round(hook);
    }
}

/**
 * The timer's callback, in paf's job (paf_timer_callback).
 * @param widget the page the timer is on
 * @param untraced unused
 * @param untraced_too unused
 * @param data the hook
 */
static void on_tick(void *widget, void *untraced, void *untraced_too, void *data)
{
    (void)untraced;
    (void)untraced_too;
    sdu_hook *hook = (sdu_hook *)data;
    if (hook->released || hook->game_in_front)
    {
        PhHandler_KillTimerCB(widget, HOOK_TIMER);
        return;
    }
    round_of(hook);
}

sdu_hook *sdu_hook_make(launcher_state *launcher)
{
    sdu_hook *hook = (sdu_hook *)vsh_new(sizeof(sdu_hook));
    if (hook == NULL)
    {
        return NULL;
    }
    const sdu_hook none = {.launcher = launcher};
    *hook = none;
    return hook;
}

int sdu_hook_round(sdu_hook *hook, int releasing)
{
    if (hook == NULL)
    {
        return releasing;
    }
    if (releasing)
    {
        hook->releasing = 1;
    }
    const int view = View_Find(TIMER_VIEW);
    void *page = view != 0 ? View_PageRoot(view, TIMER_PAGE) : NULL;
    const int timer_armed = page != NULL && PhHandler_IsTimerCB(page, HOOK_TIMER);
    // A released hook gets no timer any more; one armed as it was released stops itself at its
    // next call.
    if (hook->released)
    {
        return releasing && !timer_armed;
    }
    if (page == NULL)
    {
        // No page has the timer, and without explore_plugin no object is hooked: nothing of the
        // hook can run, and a new page gets no timer once released. The second such look in a row
        // releases it: a call that was under way at the first has ended by then.
        const int quiet = releasing && explore_data_delta() == 0;
        hook->quiet_rounds = quiet ? hook->quiet_rounds + 1 : 0;
        if (hook->quiet_rounds >= SDU_HOOK_QUIET_ROUNDS)
        {
            hook->released = 1;
        }
        return hook->released;
    }
    hook->quiet_rounds = 0;
    if (page == hook->armed_page && timer_armed)
    {
        return 0;
    }
    hook->armed_page = page;
    PhHandler_SetIntervalCB(page, HOOK_TIMER, on_tick, hook, TICK_MILLISECONDS);
    // The timer's last call may have released the hook since the check above: the timer just
    // armed would then outlive the hook, and the module's code with it.
    if (hook->released)
    {
        PhHandler_KillTimerCB(page, HOOK_TIMER);
    }
    return 0;
}

void sdu_hook_game_in_front(sdu_hook *hook, int in_front)
{
    if (hook != NULL)
    {
        hook->game_in_front = (uint32_t)in_front;
    }
}

void sdu_hook_refocus(sdu_hook *hook)
{
    if (hook != NULL)
    {
        hook->refocus = 1;
    }
}
