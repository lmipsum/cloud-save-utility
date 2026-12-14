// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The full-screen page behind a batch's pages, a copy of the Saved Data Utility's selection page
 * (ps3_savedata_plugin's page_plugin_selection): the prompt above the system's list dialog, the
 * button panel and the count and size of the saves ticked beside it, and one save's thumbnail and
 * texts for the conflict page and the delete question. The frame's lines around the list dialog are
 * an empty dialog of their own, as that page has them. Everything here opens or changes paf's
 * pages and widgets and must run in paf's job.
 */

#ifndef CSU_LIST_PAGE_H
#define CSU_LIST_PAGE_H

#include "batch_flow.h"
#include "xmb_backdrop.h"

/**
 * @name The panel's widgets
 * The button panel and its buttons, as csu_menu.json names them after ps3_savedata_plugin's.
 * @{
 */
#define LIST_PAGE_PANEL "plane_src_cmdbtn"
#define LIST_PAGE_SELECT_ALL "cmdbtn_select_all"
#define LIST_PAGE_CLEAR_ALL "cmdbtn_deselect_all"
#define LIST_PAGE_OK "cmdbtn_decide_src"
/** @} */

/**
 * Opens the page, nothing on it yet.
 * @param view the save menu's view
 * @param backdrop the XMB's looks behind it: the Saved Data Utility's, or the wallpaper alone
 *        (XMB_BACKDROP_NONE). Either goes as the pages close, which clear the Saved Data
 *        Utility's: its display mode's clearing mask is the wallpaper's too (xmb_backdrop.c).
 */
void list_page_open(int view, enum xmb_backdrop backdrop);

/** What a list dialog of the page calls; NULL where nothing is done. */
typedef struct
{
    /** X on a row. */
    list_dialog_key push;
    /** O on the list. */
    list_dialog_key back;
    /** Right on the list. */
    list_dialog_key right;
    /** A row gets the focus. */
    list_dialog_row_focus row_focus_in;
    /** A row loses the focus. */
    list_dialog_row_focus row_focus_out;
    /** A row's widget is made, which the callback then builds (list_dialog.h). */
    list_dialog_row_focus row_made;
    /** A row's widget goes (list_dialog.h). */
    list_dialog_row_gone row_gone;
} list_page_dialog_keys;

/**
 * Opens one of the system's list dialogs on the page, of its rows' sources, the frame's lines
 * around it and the prompt above it. Its callbacks get the flow as their user word.
 * @param flow the batch's flow, which keeps the dialog's sources and callbacks
 * @param name BATCH_SELECT_DIALOG or BATCH_DESTINATION_DIALOG
 * @param style its rows' layout, as the system's dialog of the same rows has it
 * @param uris its rows' sources in their order, LIST_DIALOG_URIS at most, which must stay while
 *        the dialog is open
 * @param uri_count how many uris there are, 1 to LIST_DIALOG_URIS
 * @param prompt UTF-16, NUL-ended; NULL leaves the prompt as it is
 * @param keys its callbacks, which the dialog keeps a copy of
 * @return 1 when it opened
 */
int list_page_open_dialog(batch_flow *flow, const char *name, enum list_dialog_style style,
                          const char *const *uris, uint32_t uri_count, const unsigned short *prompt,
                          const list_page_dialog_keys *keys);

/** Closes the open list dialog and its frame; nothing happens when none is open. */
void list_page_close_dialog(batch_flow *flow);

/** The open list dialog's list; NULL when none is open. */
void *list_page_dialog_list(const batch_flow *flow);

/** Dims the prompt and the open list dialog under a message over them, or brings them back. */
void list_page_dim_dialog(const batch_flow *flow, int dimmed);

/**
 * Hides the prompt and the open list dialog, which stays open, and the frame's lines, for a
 * dialog of their own; or shows them again.
 */
void list_page_show_dialog(batch_flow *flow, int shown);

/** Shows the button panel, its labels and looks the system's, or hides it. */
void list_page_show_panel(int view, int shown);

/**
 * Shows how many of a batch's saves are ticked and their size, as the selection page does, and OK
 * greyed while none is; NULL takes the counts away.
 */
void list_page_show_counts(int view, const save_batch *saves);

/** Shows one save's thumbnail and texts, as the conflict page has them; NULL takes them away. */
void list_page_show_save(batch_flow *flow, const batch_save *save);

/**
 * Shows the ticked saves as the system's delete question has them: one as list_page_show_save
 * does; more by the first one's thumbnail with a stack behind it, their count and their size.
 * list_page_show_save(NULL) takes them away.
 */
void list_page_show_selected(batch_flow *flow);

#endif
