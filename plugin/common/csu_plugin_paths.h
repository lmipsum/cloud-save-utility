// SPDX-License-Identifier: GPL-3.0-or-later
// The names and files the launcher and the save menu's view agree on, the app knowing none of
// them; with those the app shares too (csu_paths.h).

#ifndef CSU_PLUGIN_PATHS_H
#define CSU_PLUGIN_PATHS_H

#include "csu_paths.h"

// The save menu's plugin view and its pages in csu_menu.rco (plugin/menu/csu_menu.json): the
// option menu, the full-screen information page with the plane its list is made on, the delete
// question's page, and the empty page a question's dialog opens on.
#define CSU_MENU_VIEW "csu_menu"
#define CSU_MENU_PAGE "csu_menu"
#define CSU_INFO_PAGE "csu_info"
#define CSU_INFO_PLANE "csu_info_plane"
// The full-screen page of a delete question, a copy of the Saved Data Utility's.
#define CSU_DELETE_PAGE "csu_delete"
#define CSU_DIALOG_PAGE "csu_dialog"
// The dialog page's draw priority, that of the Saved Data Utility's page_dialog_fg (its 0x4dc):
// above its other pages' 0x31 and explore_plugin's list dialog, which show dimmed behind a dialog.
#define CSU_DIALOG_PAGE_PRIORITY 0x2f
// What shows around the system's list dialog, a copy of the Saved Data Utility's selection page:
// the prompt, the count and size of the saves ticked, the button panel, and a conflicting save's
// texts. The frame's lines are a dialog on an empty page of its own; a copy's conflict page has
// the answers.
#define CSU_LIST_PAGE "csu_list"
#define CSU_FRAME_PAGE "csu_frame"
#define CSU_CONFLICT_PAGE "csu_conflict"

// The row the menu acts on, which the launcher writes before it loads the view (menu_target.h).
#define CSU_MENU_TARGET CSU_TMP_DIR "menu_target"
// The view asks the launcher with it to unload the view, once the menu has closed.
#define CSU_MENU_RELEASE CSU_TMP_DIR "menu_release"
// What the XMB had the input on before the menu took it (xmb_state.h).
#define CSU_XMB_STATE CSU_TMP_DIR "xmb_state"
// The open question's dialog (heap_address.h), while it waits for an answer; recovery takes it
// away.
#define CSU_DIALOG_OPEN CSU_TMP_DIR "dialog_open"
// The plugin modules' log, which only a debug build writes (csu_log.h).
#define CSU_LOG_FILE CSU_TMP_DIR "menu.log"
// Recovery: when this file is there, the launcher closes whatever the menu has open and gives
// the input back to the XMB.
#define CSU_MENU_REFOCUS CSU_TMP_DIR "menu_refocus"

#endif
