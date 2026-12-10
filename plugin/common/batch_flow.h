// SPDX-License-Identifier: GPL-3.0-or-later
// A copy or a delete of several saves in the cloud, or a copy of the console's own saves (the
// logged-in user's or a USB device's, several or one) to the cloud, from the first of its
// full-screen pages or questions to its end: the selection page, the destination chooser, the
// conflict page, the question whether to overwrite. Its state lives on the VSH's heap and is found
// through a file, as the modules write no globals (their one segment is read-only): the save
// menu's view runs the pages and their timers in paf's job, and the launcher's thread, which
// stays, frees the state once the pages are gone, or takes them away when the view is stuck
// (menu_recovery.h).

#ifndef CSU_BATCH_FLOW_H
#define CSU_BATCH_FLOW_H

#include <stdint.h>

#include "csu_paths.h"
#include "destination.h"
#include "list_dialog.h"
#include "local_saves.h"
#include "made_rows.h"
#include "sfo.h"
#include "pad.h"
#include "paf_surface.h"
#include "row_texts.h"
#include "save_batch.h"

// The list dialogs' names, as explore_plugin knows them while they are open.
#define BATCH_SELECT_DIALOG "csu_select_dialog"
#define BATCH_DESTINATION_DIALOG "csu_destination_dialog"
// Room for the query an upload's selection list shows its saves from (upload_query.h), as
// explore_plugin keeps a list's (sdu_options_hook.h).
#define BATCH_QUERY_BYTES 512
// Room for the title of an upload's USB device; a longer one is left out, and the device named by
// its number.
#define BATCH_DEVICE_BYTES 64
// Room for a savedata folder's path, and for the selection list's address of the saves in the
// cloud: CSU_XMB_URL_HOST, the view's file, '#' and the view, for the longest view.
#define BATCH_FILE_BYTES 64
#define BATCH_VIEW_BYTES SAVE_BATCH_VIEW_BYTES
#define BATCH_URI_BYTES                                                                            \
    (sizeof CSU_XMB_URL_HOST - 1 + SAVE_BATCH_VIEW_FILE_BYTES - 1 + 1 + BATCH_VIEW_BYTES)
// Room for an XMB command the flow hands explore_plugin, which reads it after the call.
#define BATCH_COMMAND_BYTES 40
// The id of the flow's tick, a timer on the list page (CSU_LIST_PAGE).
#define BATCH_TICK_TIMER 0x7e
// The id of the timer on the list page that ends the flow once its answered dialog is deleted.
#define BATCH_FINISH_TIMER 0x7f
// Room for a question's text while it waits to open; more is left out.
#define BATCH_QUESTION_UNITS 192
// The texture slot of the thumbnail's icon.
#define BATCH_THUMBNAIL_ICON_SLOT 0
// The planes stacked behind the thumbnail of more than one save, as the Saved Data Utility's.
#define BATCH_THUMBNAIL_STACK 5

/** What a flow does. */
enum batch_kind
{
    /** Copies the row's save: the chooser, then a refusal when the destination has the save. */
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
     * single save's copy to the cloud).
     */
    BATCH_STEP_QUESTION,
};

/** A flow's questions over its pages (batch_question.h). */
typedef struct
{
    /**
     * A question waiting to open until X and O are up, as the Saved Data Utility's input is locked
     * until it asks: its kind (enum question_kind), its answer's handler and its text; none waits
     * while waiting is 0.
     */
    uint8_t waiting;
    uint8_t kind;
    void (*answer)(int result, void *data);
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
     * A page of the view and its widget, or the open list dialog, to get the input once the
     * answered dialog is gone; NULL and 0 when none is waiting.
     */
    const char *refocus_page;
    void *refocus_widget;
    uint8_t refocus_list_dialog;
} batch_question;

/** A flow waiting to end once its answered question's dialog is deleted (batch_question.h). */
typedef struct
{
    /** Whether it waits, how it ends then (enum menu_end), and the ticks it has waited. */
    uint8_t waiting;
    uint8_t end;
    uint8_t ticks;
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
    char uri[BATCH_URI_BYTES];
    /** The open list dialog's name; NULL when none is open. */
    const char *dialog;
    /** Whether the open list dialog is ready, its list built: the flow's tick touches it only then.
     */
    uint8_t dialog_ready;
    /** The save menu's view, whose pages show. */
    int view;
    enum batch_kind kind;
    enum batch_step step;
    save_batch *saves;
    /** The view of the saves to choose from the selection page shows (save_batch_view_file). */
    char select_view[BATCH_VIEW_BYTES];
    /** The selection page's row focused as it opens: the save the menu was opened on. */
    uint32_t start_row;
    /** The rows of the user's saves (BATCH_UPLOAD_SELECTED) the list has made, and their saves. */
    made_rows made;
    /**
     * The system's database's saves a copy may take (BATCH_UPLOAD_SELECTED), asked for as the
     * selection page opens (select_page.h); NULL once noted, or when it could not be asked.
     */
    struct save_query *query;

    /** The command that focuses that row, which explore_plugin reads after it is handed over. */
    char focus_command[BATCH_COMMAND_BYTES];
    /**
     * The selection page's scroll of the focused row's sub-title, and the row whose sub-title and
     * detail it shows; NULL, -1: none (row_info.h).
     */
    void *subtitle_scroll;
    int32_t info_row;
    /** The width of the row's detail, from the panel's layout; 0 until laid out. */
    float detail_width;
    /** The last focused save's sub-title and detail (row_texts.h); NULL until one was read. */
    row_texts *row_texts;
    /** The XMB's list that was faded out behind the pages; NULL when none was. */
    void *xmb_list;
    /** The dialog that draws the frame's lines, and the conflict page's message; NULL when gone. */
    void *frame;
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

    /** How many of the copy's saves the destination refused as the copy started. */
    uint32_t conflicts;
    /** The list page's thumbnail of a save, and the pool its icons are made in; NULL until made. */
    void *thumbnail;
    surface_pool thumbnail_pool;
    /** The planes behind the thumbnail when it stands for more saves; NULL when not shown. */
    void *thumbnail_stack[BATCH_THUMBNAIL_STACK];
    /**
     * Where an upload's saves are, the logged-in user's or a USB device's, and the query its
     * selection list shows them from (select_page.h). Unused by the other kinds, and the query by
     * a single save's upload.
     */
    destination source;
    char source_query[BATCH_QUERY_BYTES];
    /** The title of an upload's USB device, as the Saved Data Utility names it; "" if not known. */
    char source_device[BATCH_DEVICE_BYTES];
    /** The title of the upload's save the page shows, read as it shows it (list_page.h). */
    char save_title[SFO_TITLE_MAX + 1];
    /** The destination chosen. */
    destination chosen;
    /** The VSH's pad state, which a waiting question watches, as the launcher kept it. */
    vsh_pad pad;
} batch_flow;

/**
 * Starts a flow for a batch, which is the flow's from then on.
 * @return the flow; NULL when it could not be kept, and the batch is freed
 */
batch_flow *batch_flow_start(int view, enum batch_kind kind, save_batch *saves);

/**
 * Fades the XMB's list out behind the flow's pages again: as explore_plugin's list dialog opens,
 * explore_plugin puts that list's focused item, its folder's icon, back at full alpha (its list
 * state setter 0x6b6a8, mode 0: 0x6b93c), where the system's pages show nothing.
 */
void batch_flow_hide_xmb_list(const batch_flow *flow);

/** The open flow; NULL when none is. */
batch_flow *batch_flow_open(void);

/**
 * The flow a callback was handed as its data; NULL once the flow ended, as a callback queued before
 * the end may still come (batch_flow_end).
 */
batch_flow *batch_flow_live(void *data);

/**
 * Takes away what a flow shows outside the save menu's pages: its timers and its sub-title's
 * scroll, its list dialog, its frame and message and its hints; the XMB's
 * list shows again, its category with explore_plugin's focus. The thumbnail lets go of its icon.
 */
void batch_flow_take_down(batch_flow *flow);

/** Frees the pool of the flow's thumbnail icons, once the list page that showed them is closed. */
void batch_flow_release(batch_flow *flow);

/**
 * Ends the open flow, which is taken down and released already. It stays on the heap for at least
 * one whole launcher round more (batch_ended.h): a callback of paf's job or explore_plugin's that
 * was queued before its pages and its list dialog were closed may still get it, and finds it with
 * nothing left open.
 */
void batch_flow_end(batch_flow *flow);

/** On the launcher's thread, once a round: frees the flows that ended before the last round. */
void batch_flow_free_ended(void);

/** As the console starts: forgets a flow kept from before, whose state is gone. */
void batch_flow_forget(void);

#endif
