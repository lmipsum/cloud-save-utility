// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A flow: a copy or a delete of several saves in the cloud, or a copy of the console's own saves
 * (the logged-in user's or a USB device's, several or one) to the cloud, from its first full-screen
 * page or question to its end. Its pages are the selection page, the destination chooser, the
 * conflict page, the question whether to overwrite and, under the question of a game's saves, the
 * delete page.
 *
 * The flow's state lives on the VSH's heap and is found through the file CSU_BATCH_OPEN
 * (heap_address_file.h), because the modules write no globals: their one segment is read-only.
 * Both modules use the state:
 * - The save menu's view (csu_menu.sprx) makes the flow (batch_flow_start.h) and runs its pages,
 *   callbacks and timers in paf's job. There it calls batch_flow_open, batch_flow_live,
 *   batch_flow_hide_xmb_list, batch_flow_show_focused_xmb_item, and at the flow's end
 * batch_flow_take_down, batch_flow_release and batch_flow_end.
 * - The launcher (csu_launcher.sprx), which stays loaded, works on its own thread. Its recovery of
 *   a stuck view (menu_recovery.h) takes the open flow down, releases and ends it with the same
 *   calls, outside paf's job. Each launcher round frees the flows that ended
 *   (batch_flow_free_listed, batch_flow_free_ended); at the console's start the launcher forgets a
 *   flow from before (batch_flow_forget).
 */

#ifndef CSU_BATCH_FLOW_H
#define CSU_BATCH_FLOW_H

#include <stdint.h>

#include "batch_ended_rule.h"
#include "csu_paths.h"
#include "destination.h"
#include "list_dialog.h"
#include "pad.h"
#include "paf_surface.h"
#include "save_batch.h"
#include "select_made_rows.h"
#include "select_row_texts.h"
#include "sfo.h"

/**
 * @name The list dialogs' names
 * explore_plugin knows an open list dialog by its name.
 * @{
 */
#define BATCH_SELECT_DIALOG "csu_select_dialog"
#define BATCH_DESTINATION_DIALOG "csu_destination_dialog"
/** @} */
/**
 * Room, in bytes, for the query an upload's selection list shows its saves from (upload_query.h);
 * explore_plugin keeps a list's query in as much (sdu_options_hook.h).
 */
#define BATCH_QUERY_BYTES 512
/**
 * Room, in bytes, for the title of a USB device, which keeps as much of a longer one as fits
 * (copy_place_name_rule.h).
 */
#define BATCH_DEVICE_BYTES 64
/** Room, in bytes, for a savedata folder's path. */
#define BATCH_FILE_BYTES 64
/** Room, in bytes, for a view's letters (save_batch.h). */
#define BATCH_VIEW_BYTES SAVE_BATCH_VIEW_BYTES
/**
 * Room, in bytes, for the selection list's address of the saves in the cloud: CSU_XMB_URL_HOST,
 * the view's file, '#' and the longest view.
 */
#define BATCH_URI_BYTES                                                                            \
    (sizeof CSU_XMB_URL_HOST - 1 + SAVE_BATCH_VIEW_FILE_BYTES - 1 + 1 + BATCH_VIEW_BYTES)
/**
 * Room, in bytes, for an XMB command the flow hands explore_plugin, which reads it after the call.
 */
#define BATCH_COMMAND_BYTES 40
/** The id of the flow's tick, a timer on the list page (CSU_LIST_PAGE). */
#define BATCH_TICK_TIMER 0x7e
/** The id of the timer on the list page that ends the flow once its answered dialog is deleted. */
#define BATCH_FINISH_TIMER 0x7f
/** Room, in UTF-16 units, for a question's text while it waits to open; more is left out. */
#define BATCH_QUESTION_UNITS 192
/** The texture slot of the thumbnail's icon. */
#define BATCH_THUMBNAIL_ICON_SLOT 0
/**
 * The planes stacked behind the thumbnail of more than one save, as the Saved Data Utility shows.
 */
#define BATCH_THUMBNAIL_STACK 5

/** What a flow does. */
enum batch_kind
{
    /**
     * Copies the row's save: the chooser, then, when the destination has the save, the questions
     * whether to overwrite it, or another user's refusal.
     */
    BATCH_COPY_SAVE,
    /** Copies every save of the row's game: the chooser, then the conflict page. */
    BATCH_COPY_GAME,
    /** Copies the saves ticked on the selection page: the chooser, then the conflict page. */
    BATCH_COPY_SELECTED,
    /** Deletes the saves ticked on the selection page, after a question. */
    BATCH_DELETE_SELECTED,
    /**
     * Copies the logged-in user's saves, or a USB device's, ticked on the selection page to the
     * cloud, after a question, then the conflict page for each the cloud has.
     */
    BATCH_UPLOAD_SELECTED,
    /**
     * Copies a save of the logged-in user's, or a USB device's, to the cloud after the question
     * whether to copy it; then the question whether to overwrite, when the cloud has a save of its
     * name.
     */
    BATCH_UPLOAD_SAVE,
    /**
     * Deletes the saves of the row's game except those the logged-in user has, after a notice for
     * each of those and a question.
     */
    BATCH_DELETE_GAME,
};

/** The page a flow shows. */
enum batch_step
{
    /** The selection page: the saves' list with their boxes, and the button panel. */
    BATCH_STEP_SELECT,
    /** The destination chooser. */
    BATCH_STEP_DESTINATION,
    /** The conflict page of one save. */
    BATCH_STEP_CONFLICT,
    /**
     * A dialog over the pages: the delete or the copy question, whether to cancel the copy, the
     * refusal of a single save's copy, or whether to overwrite (after the conflict page, or for a
     * single save's copy).
     */
    BATCH_STEP_QUESTION,
};

/** A flow's questions over its pages (batch_question.h). */
typedef struct
{
    /**
     * Whether a question waits to open; 0 when none waits. A question waits until X and O are up,
     * as the Saved Data Utility locks its input until it asks.
     */
    uint8_t waiting;
    /** The waiting question's kind (enum question_kind). */
    uint8_t kind;
    /** The waiting question's answer handler. */
    void (*answer)(int result, void *data);
    /** The waiting question's text, UTF-16, NUL-ended. */
    unsigned short text[BATCH_QUESTION_UNITS];
    /** The open question's dialog until it answers; NULL when none is open. */
    void *open;
    /**
     * The answered question's dialog while it fades out, its widgets with their callbacks and
     * textures still there; NULL once it is deleted.
     */
    void *answered;
    /** The widgets on the question's page while the last question's dialog is there. */
    int32_t page_widgets;
    /**
     * The page of the view that gets the input once the answered dialog is gone; NULL when no page
     * waits for it.
     */
    const char *refocus_page;
    /** The widget of refocus_page that gets the input. */
    void *refocus_widget;
    /** Whether the open list dialog gets the input once the answered dialog is gone. */
    uint8_t refocus_list_dialog;
    /**
     * Whether the last question's dialog is a notice on the list page (QUESTION_PAGE_NOTICE), which
     * the page's O answers.
     */
    uint8_t page_notice;
} batch_question;

/** A flow waiting to end once its answered question's dialog is deleted (batch_question.h). */
typedef struct
{
    uint8_t waiting; ///< Whether the flow waits to end.
    uint8_t end;     ///< How the flow ends then (enum menu_end).
    uint8_t ticks;   ///< The ticks the flow has waited.
} batch_finish;

/** The overwrite question's dialog (overwrite_dialog.h). */
typedef struct
{
    /** The dialog until it is deleted; NULL when none is there. */
    void *dialog;
    /** The number of the flow's overwrite question it is, which its layout is handed. */
    uint32_t number;
    /** Whether its contents are laid out. */
    uint8_t laid_out;
} batch_overwrite;

/** A flow's state. */
typedef struct
{
    /** What the open list dialog shows and calls; explore_plugin keeps pointers into it. */
    list_dialog_source list;
    /** The address the selection list shows; list points into it. */
    char uri[BATCH_URI_BYTES];
    /** The open list dialog's name; NULL when none is open. */
    const char *dialog;
    /**
     * Whether the open list dialog is ready, its list built: the flow's tick touches it only then.
     */
    uint8_t dialog_ready;
    /** The save menu's view, whose pages show. */
    int view;
    /** What the flow does. */
    enum batch_kind kind;
    /** The page the flow shows. */
    enum batch_step step;
    /** The saves the flow acts on, or chooses from; the flow frees them as it is freed. */
    save_batch *saves;
    /** The view of the saves to choose from the selection page shows (save_batch_view_file). */
    char select_view[BATCH_VIEW_BYTES];
    /** The selection page's row focused as it opens: the save the menu was opened on. */
    uint32_t start_row;
    /** The rows of the user's saves (BATCH_UPLOAD_SELECTED) the list has made, and their saves. */
    select_made_rows made;
    /**
     * The system's database's saves a copy may take (BATCH_UPLOAD_SELECTED), asked for as the
     * selection page opens (select_page.h); NULL once noted, or when it could not be asked.
     */
    struct save_query *query;

    /** The command that focuses start_row, which explore_plugin reads after it is handed over. */
    char focus_command[BATCH_COMMAND_BYTES];
    /**
     * The selection page's scroll of the focused row's sub-title (select_row_info.h); NULL when
     * none is shown.
     */
    void *subtitle_scroll;
    /** The row whose sub-title and detail the selection page shows; -1 when none. */
    int32_t info_row;
    /** The width of the row's detail, from the panel's layout; 0 until laid out. */
    float detail_width;
    /**
     * The last focused save's sub-title and detail (select_row_texts.h); NULL until one was read.
     */
    select_row_texts *row_texts;
    /** The XMB's list that was faded out behind the pages; NULL when none was. */
    void *xmb_list;
    /** The dialog that draws the frame's lines; NULL when gone. */
    void *frame;
    /** The conflict page's message dialog; NULL when gone. */
    void *message;
    /** The question waiting, open or answered, and the page that gets the input after it. */
    batch_question question;
    /** Whether and how the flow ends once its answered question's dialog is deleted. */
    batch_finish finish;
    /** The overwrite question's dialog and its layout. */
    batch_overwrite overwrite;
    /** Whether the selection's button panel is laid out, which waits for its labels' widths. */
    uint8_t panel_placed;
    /**
     * Whether the conflict page's button column is laid out for the save it shows, which waits
     * for its labels' widths as the panel's does.
     */
    uint8_t column_placed;
    /** Whether the selection's buttons, not its list, have the input. */
    uint8_t in_panel;
    /** Set as the flow ends (batch_flow_end): a callback that still comes does nothing. */
    uint8_t ended;
    /** The conflict page's "Apply to All". */
    uint8_t apply_to_all;
    /** The save the conflict page shows. */
    uint32_t conflict;
    /** The save a delete keeps whose notice shows (kept_saves.h). */
    uint32_t kept_shown;

    /** How many of the copy's saves the destination refused as the copy started. */
    uint32_t conflicts;
    /** The list page's thumbnail of a save; NULL until made. */
    void *thumbnail;
    /** The pool the thumbnail's icons are made in; empty until made. */
    surface_pool thumbnail_pool;
    /** The planes behind the thumbnail when it stands for more saves; NULL when not shown. */
    void *thumbnail_stack[BATCH_THUMBNAIL_STACK];
    /** Where the saves are: the cloud, or an upload's logged-in user or USB device. */
    destination source;
    /**
     * The query an upload's selection list shows its saves from (select_page.h). Unused by the
     * other kinds and by a single save's upload.
     */
    char source_query[BATCH_QUERY_BYTES];
    /** The title of an upload's USB device, as the Saved Data Utility names it; "" if not known. */
    char source_device[BATCH_DEVICE_BYTES];
    /** The title of the upload's save the page shows, read as it shows it (list_page.h). */
    char save_title[SFO_TITLE_MAX + 1];
    /** The destination chosen. */
    destination chosen;
    /**
     * The title of the chosen USB device, as its row in the chooser has it, as much as fits; "" if
     * not known, and for the other destinations.
     */
    char chosen_device[BATCH_DEVICE_BYTES];
    /** How many of a single save's overwrite questions the user answered Yes. */
    unsigned char overwrite_answers;
    /** The VSH's pad state, which a waiting question watches, as the launcher kept it. */
    vsh_pad pad;
} batch_flow;

/**
 * Fades the XMB's list out behind the flow's pages again. As explore_plugin's list dialog opens,
 * explore_plugin puts the XMB list's focused item, the folder's icon, back at full alpha, where the
 * system's pages show nothing (explore_plugin's list state setter at
 * ELF 0x6b6a8, mode 0 at 0x6b93c; firmware not recorded). Nothing happens when the faded list is
 * gone. In paf's job.
 * @param flow the open flow
 */
void batch_flow_hide_xmb_list(const batch_flow *flow);

/**
 * Shows the focused item of the XMB's list the flow faded out, the game folder's icon, at once, the
 * list's other items staying faded out. Nothing happens when the faded list is gone. In paf's job.
 * @param flow the open flow
 */
void batch_flow_show_focused_xmb_item(const batch_flow *flow);

/**
 * The open flow, as CSU_BATCH_OPEN names it; NULL when none is open. The flow may have ended
 * already in paf's job while the file still names it: a caller outside paf's job checks it with
 * batch_flow_live.
 */
batch_flow *batch_flow_open(void);

/**
 * The flow a callback was handed as its data, while it has not ended. A callback that paf's job or
 * explore_plugin queued before the flow's end may still come after it (batch_flow_end).
 * @param data the callback's data: a flow, or NULL
 * @return the flow; NULL when data is NULL or the flow ended
 */
batch_flow *batch_flow_live(void *data);

/**
 * Takes away what a flow shows outside the save menu's pages: its timers, its sub-title's scroll,
 * its list dialog, its frame and message dialogs and the button hints. The thumbnail lets go of its
 * icon. The XMB's list shows again, and its category gets explore_plugin's focus.
 * In paf's job, or on the launcher's thread by its recovery of a stuck view (menu_recovery.h).
 * @param flow a flow that has not ended
 */
void batch_flow_take_down(batch_flow *flow);

/**
 * Frees the pool of the flow's thumbnail icons. Only once the list page that showed them is
 * closed, after batch_flow_take_down.
 * @param flow the flow
 */
void batch_flow_release(batch_flow *flow);

/**
 * Ends the open flow, which is taken down and released already, and deletes CSU_BATCH_OPEN. The
 * flow stays on the heap for at least one whole launcher round more (batch_ended.h), so that a
 * callback of paf's job or of explore_plugin's that was queued before the flow's pages and list
 * dialog were closed still finds it, ended and with nothing left open. Should the hand-over fail,
 * the flow is never freed: a leak rather than a flow that seems open.
 * @param flow the open flow; it must not be ended twice
 */
void batch_flow_end(batch_flow *flow);

/**
 * Frees the flows that ended before the last launcher round, with their saves, and marks those
 * that ended since as seen (batch_ended_round). On the launcher's thread, once a round, and twice
 * as the launcher is torn down.
 */
void batch_flow_free_ended(void);

/**
 * batch_flow_free_ended on the files that the launcher round's one pass over CSU_TMP_DIR listed
 * (batch_ended_round_listed). On the launcher's thread.
 * @param listing the ended flows' files the round's pass found
 */
void batch_flow_free_listed(const batch_ended_listing *listing);

/**
 * Forgets a flow kept from before the console started, whose state went with the VSH's heap: its
 * CSU_BATCH_OPEN and its ended files are deleted. On the launcher's thread, as it starts.
 */
void batch_flow_forget(void);

#endif
