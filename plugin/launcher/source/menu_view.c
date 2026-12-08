// SPDX-License-Identifier: GPL-3.0-or-later
// paf::View::InitParam and its use by xmb_plugin, which loads each of its plugins with
// View_LoadAsync (4.82/4.88 vsh.self).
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
#include "csu_text.h"
#include "paf.h"
#include "vsh_types.h"
#include "xmb_state.h"
#include "vsh_plugins.h"

#define MENU_PARENT VSH_XMB_PLUGIN
#define PLUGIN_DIR CSU_APP_DIR "plugins/"
#define MENU_RCO PLUGIN_DIR "csu_menu.rco"
#define MENU_SPRX PLUGIN_DIR "csu_menu.sprx"
// Below explore_plugin's 0x31, so the menu is drawn over the XMB, and above the clock's 0x14; at
// the default 100 the XMB's background covers it.
#define MENU_DRAW_PRIORITY 0x30
// What xmb_plugin sets for every plugin of its table.
#define XMB_PLUGIN_FLAG 1

/** paf::View::InitParam, 0xcc bytes; its constructor sets the defaults noted. */
typedef struct
{
    vsh_string name;          // 0x00: the view's name, for View::Find
    vsh_string parent;        // 0x1c: "xmb_plugin" for xmb's plugins
    uint32_t callbacks[4];    // 0x38: 0
    vsh_string rco;           // 0x48: resource file
    uint32_t unknown64;       // 0x64: 0
    uint32_t draw_priority;   // 0x68: 100; explore_plugin 0x31
    uint32_t unknown6c;       // 0x6c: -1
    int32_t memory_container; // 0x70: -1
    uint32_t heap_size;       // 0x74: 0, paf's heap
    uint32_t heap;            // 0x78: 0
    uint32_t graphics_size;   // 0x7c: 0, shared
    uint32_t unknown80;       // 0x80: 0
    uint32_t unknown84;       // 0x84: 0
    uint32_t unknown88;       // 0x88: 0xff00
    uint32_t arguments[3];    // 0x8c: std::map, its head node on the heap
    vsh_string sprx;          // 0x98: module file
    uint32_t xmb_flag;        // 0xb4: 0
    uint32_t module_flags;    // 0xb8: 0; passed to the module's load
    uint32_t flags;           // 0xbc: 0xc
    uint32_t unknownc0[3];    // 0xc0: 0
} vsh_view_init_param;

_Static_assert(sizeof(vsh_view_init_param) == 0xcc, "paf::View::InitParam is 0xcc bytes");

/** Sets an empty, just constructed VSH string, as basic_string::assign(const char *) would. */
static int vsh_string_set(vsh_string *string, const char *text)
{
    const size_t length = csu_text_length(text);
    char *target = string->data.text;
    if (length > VSH_STRING_IN_PLACE)
    {
        target = (char *)vsh_new((unsigned int)length + 1);
        if (target == NULL)
        {
            return 0;
        }
        string->data.heap = target;
        string->capacity = (uint32_t)length;
    }
    for (size_t i = 0; i <= length; ++i)
    {
        target[i] = text[i];
    }
    string->size = (uint32_t)length;
    return 1;
}

/** Frees what a VSH string holds on the heap, as its destructor would. */
static void vsh_string_free(vsh_string *string)
{
    if (string->capacity > VSH_STRING_IN_PLACE)
    {
        vsh_delete(string->data.heap);
    }
    string->capacity = VSH_STRING_IN_PLACE;
    string->size = 0;
}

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
    vsh_view_init_param init_param;
    View_InitParam_ctor(&init_param);
    const int asked = vsh_string_set(&init_param.name, CSU_MENU_VIEW) &&
                      vsh_string_set(&init_param.parent, MENU_PARENT) &&
                      vsh_string_set(&init_param.rco, MENU_RCO) &&
                      vsh_string_set(&init_param.sprx, MENU_SPRX);
    if (asked)
    {
        init_param.xmb_flag = XMB_PLUGIN_FLAG;
        init_param.module_flags = XMB_PLUGIN_FLAG;
        init_param.draw_priority = MENU_DRAW_PRIORITY;
        View_LoadAsync(&init_param, (void *)on_view_loaded, 1);
    }
    else
    {
        launcher_state_handler_ran(state);
    }
    // InitParam has no exported destructor; paf copied what it needs. The map's head node, which
    // the constructor allocates, stays: how to free it is not known, and it is 0x50 bytes a load.
    vsh_string_free(&init_param.name);
    vsh_string_free(&init_param.parent);
    vsh_string_free(&init_param.rco);
    vsh_string_free(&init_param.sprx);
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
