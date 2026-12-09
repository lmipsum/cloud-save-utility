// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu_view.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "focused_row.h"
#include "launcher_state.h"
#include "list_switch.h"
#include "menu_interface.h"
#include "menu_release.h"
#include "menu_target.h"
#include "option_menu.h"
#include "csu_log.h"
#include "plugin_paths.h"
#include "csu_file.h"
#include "paf.h"
#include "xmb_state.h"
#include "view_load.h"

#define PLUGIN_DIR CSU_APP_DIR "plugins/"
#define MENU_RCO PLUGIN_DIR "csu_menu.rco"
#define MENU_SPRX PLUGIN_DIR "csu_menu.sprx"
// Below explore_plugin's 0x31, so the menu is drawn over the XMB, and above the clock's 0x14; at
// the default 100 the XMB's background covers it.
#define MENU_DRAW_PRIORITY 0x30

/** Whether the target is a Saved Data Utility save, for the app's Copy or Copy Multiple. */
static int target_is_local(void)
{
    menu_head head;
    return menu_target_peek(&head) && head.kind == ROW_RECORD_LOCAL;
}

/**
 * The app's Copy or Copy Multiple on the target, through the view's own interface, as the system's
 * Options menu closed for it already.
 * @return 0 when it did not run
 */
static int open_local(int view)
{
    const void *const *entries = (const void *const *)plugin_GetInterface(view, MENU_INTERFACE_ID);
    const menu_interface_open open =
        entries != NULL ? (menu_interface_open)entries[MENU_INTERFACE_OPEN_LOCAL] : NULL;
    if (open == NULL)
    {
        csu_log("no local copy in the menu view");
        return 0;
    }
    // As before the options menu, so that the view's last page can give the input back so.
    xmb_state_save(XMB_STATE_LABELS_HIDDEN);
    return open(view);
}

/**
 * paf's handler once the view is up, in paf's job, where explore_plugin moves its lists too: opens
 * the menu, else gives it up again. explore_plugin opens its own menu at once; this view loads
 * meanwhile, and the XMB may move on, as when Triangle came while a folder opened. So the menu
 * opens only while the XMB is still on the target's row, where Triangle found it. A save of the
 * Saved Data Utility's names itself in the target, so its copy runs wherever the XMB is. Once the
 * launcher tears down, the menu does not open.
 */
static void on_view_loaded(void *view)
{
    launcher_state *state = launcher_state_find();
    const int tearing_down = state == NULL || launcher_state_tearing_down(state);
    const int local = target_is_local();
    const int moved_on = view != NULL && !tearing_down && !local && !focused_row_is_target();
    if (moved_on)
    {
        csu_log("XMB moved on: menu not opened");
    }
    const int opened =
        view != NULL && !tearing_down && !moved_on &&
        (local ? open_local((int)(uintptr_t)view) : option_menu_open((int)(uintptr_t)view));
    if (!opened)
    {
        xmb_state_restore();
        cellFsUnlink(CSU_MENU_TARGET);
        menu_release_request(MENU_RELEASE_ONLY);
    }
    launcher_state_handler_ran(state);
}

/** paf's handler once the view is gone: gets its name; nothing is left to do then. */
static void on_view_unloaded(const char *name)
{
    (void)name;
    launcher_state *state = launcher_state_find();
    if (state != NULL)
    {
        launcher_state_set_view_unloading(state, 0);
    }
    launcher_state_handler_ran(state);
}

int menu_view_loaded(void)
{
    return View_Find(CSU_MENU_VIEW) != 0;
}

int menu_view_page_open(void)
{
    static const char *const kPages[] = {CSU_INFO_PAGE,  CSU_DELETE_PAGE,   CSU_LIST_PAGE,
                                         CSU_FRAME_PAGE, CSU_CONFLICT_PAGE, CSU_DIALOG_PAGE};
    const int view = View_Find(CSU_MENU_VIEW);
    for (size_t i = 0; view != 0 && i < sizeof kPages / sizeof kPages[0]; ++i)
    {
        // A page's root is there from its open to its close.
        if (View_PageRoot(view, kPages[i]) != NULL)
        {
            return 1;
        }
    }
    return 0;
}

int menu_view_load(launcher_state *state)
{
    if (!csu_file_exists(MENU_RCO) || !csu_file_exists(MENU_SPRX))
    {
        csu_log("menu view files missing");
        return 0;
    }
    if (!launcher_state_hand_handler(state))
    {
        csu_log("launcher tears down: menu view not loaded");
        return 0;
    }
    const view_request request = {CSU_MENU_VIEW, MENU_RCO, MENU_SPRX, MENU_DRAW_PRIORITY};
    const int asked = view_load(&request, (void *)on_view_loaded);
    if (!asked)
    {
        launcher_state_handler_ran(state);
    }
    return asked;
}

int menu_view_unloading(const launcher_state *state)
{
    return launcher_state_view_unloading(state);
}

void menu_view_unload(launcher_state *state)
{
    // A second unload of the same view could leave its handler uncalled, and counted.
    if (menu_view_loaded() && !menu_view_unloading(state))
    {
        launcher_state_set_view_unloading(state, 1);
        launcher_state_count_handler(state);
        View_UnloadAsync(CSU_MENU_VIEW, (void *)on_view_unloaded, 1);
    }
}

int menu_view_take_release(launcher_state *state)
{
    enum menu_release_then then = MENU_RELEASE_ONLY;
    if (!menu_release_take(&then))
    {
        return 0;
    }
    menu_view_unload(state);
    // The switch waits on explore_plugin's commands, which a teardown does not wait for.
    if (then == MENU_RELEASE_SWITCH_LIST && !launcher_state_tearing_down(state))
    {
        list_switch_to_kept_view();
    }
    return 1;
}
