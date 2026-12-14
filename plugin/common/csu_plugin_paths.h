// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The names and files the plugin modules agree on, the app knowing none of them; the ones the app
 * shares too are in csu_paths.h.
 */

#ifndef CSU_PLUGIN_PATHS_H
#define CSU_PLUGIN_PATHS_H

#include "csu_paths.h"

/**
 * @name The save menu's view and its pages
 * The view and its pages in csu_menu.rco (plugin/menu/csu_menu.json).
 * @{
 */
/** The save menu's plugin view. */
#define CSU_MENU_VIEW "csu_menu"
/** The option menu's page. */
#define CSU_MENU_PAGE "csu_menu"
/** The full-screen information page. */
#define CSU_INFO_PAGE "csu_info"
/** The information page's plane, which its list is made on. */
#define CSU_INFO_PLANE "csu_info_plane"
/** The delete question's full-screen page, a copy of the Saved Data Utility's. */
#define CSU_DELETE_PAGE "csu_delete"
/** The empty page a question's dialog opens on. */
#define CSU_DIALOG_PAGE "csu_dialog"
/**
 * The dialog page's draw priority, that of the Saved Data Utility's page_dialog_fg
 * (ps3_savedata_plugin's 0x4dc; firmware version and address kind not recorded). A lower number
 * draws on top: the dialog page is above the utility's other pages (0x31) and explore_plugin's
 * list dialog, which show dimmed behind the dialog.
 */
#define CSU_DIALOG_PAGE_PRIORITY 0x2f
/**
 * The page around the system's list dialog, a copy of the Saved Data Utility's selection page: the
 * prompt, the count and size of the saves ticked, the button panel, and a conflicting save's texts.
 */
#define CSU_LIST_PAGE "csu_list"
/** The empty page of the dialog that draws the list's frame lines. */
#define CSU_FRAME_PAGE "csu_frame"
/** A copy's conflict page, with the answers. */
#define CSU_CONFLICT_PAGE "csu_conflict"
/** @} */

/**
 * @name The launcher's and the view's files
 * In CSU_TMP_DIR.
 * @{
 */
/** The row the menu acts on, which the launcher writes before it loads the view (menu_target.h). */
#define CSU_MENU_TARGET CSU_TMP_DIR "menu_target"
/** The view's request to the launcher to unload the view, once the menu has closed. */
#define CSU_MENU_RELEASE CSU_TMP_DIR "menu_release"
/** What the XMB had the input on before the menu took it (xmb_state.h). */
#define CSU_XMB_STATE CSU_TMP_DIR "xmb_state"
/**
 * The open question's dialog (heap_address_file.h), while it waits for an answer; recovery takes it
 * away.
 */
#define CSU_DIALOG_OPEN CSU_TMP_DIR "dialog_open"
/**
 * The log the launcher, the save menu and the proxy all append to, which only a debug build writes
 * (csu_log.h).
 */
#define CSU_LOG_FILE CSU_TMP_DIR "menu.log"
/**
 * Recovery: when this file is there, the launcher closes whatever the menu has open and gives the
 * input back to the XMB.
 */
#define CSU_MENU_REFOCUS CSU_TMP_DIR "menu_refocus"
/**
 * The app's register request while the launcher registers its batch: the request is renamed, so
 * that the app can write a new one meanwhile (plugin/launcher save_register.h).
 */
#define CSU_REGISTER_TAKING CSU_REGISTER_REQUEST ".taking"
/** @} */

#endif
