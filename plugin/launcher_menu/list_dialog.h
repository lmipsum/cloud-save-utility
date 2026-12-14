// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * explore_plugin's list dialog: a full-screen PhXmList of the rows an XMB list address gives, as
 * the Saved Data Utility shows the saves to copy or delete and the destinations of a copy. It is
 * explore_plugin's own, so its rows look and move as the XMB's; who opens it gets its keys through
 * callbacks, in paf's job. The functions below run in paf's job too; list_dialog_close also runs
 * on the launcher's thread when its recovery takes a stuck flow down (batch_flow_take_down).
 * The ps3_savedata_plugin addresses cited here are ELF addresses; their firmware is not recorded.
 */

#ifndef CSU_LIST_DIALOG_H
#define CSU_LIST_DIALOG_H

#include <stdint.h>

/** The callbacks explore_plugin keeps for an open dialog; one not set (0) is not called. */
#define LIST_DIALOG_CALLBACKS 14
/** The places, in list_dialog_source's callbacks, of those callbacks used here. */
enum list_dialog_callback
{
    /** X on a row: list_dialog_key. */
    LIST_DIALOG_ON_PUSH = 0,
    /** O: list_dialog_key. */
    LIST_DIALOG_ON_BACK = 1,
    /** Right: list_dialog_key. */
    LIST_DIALOG_ON_RIGHT = 5,
    /**
     * A row's widget is made: list_dialog_row_focus; set, the callback builds the row itself
     * through its data's interface (as ps3_savedata_plugin's 0x206d4), else explore_plugin does.
     */
    LIST_DIALOG_ON_ROW_MADE = 6,
    /** A row's widget goes: list_dialog_row_gone (ps3_savedata_plugin's 0x20600). */
    LIST_DIALOG_ON_ROW_GONE = 7,
    /** A row gets the focus: list_dialog_row_focus. */
    LIST_DIALOG_ON_ROW_FOCUS_IN = 8,
    /** A row loses the focus: list_dialog_row_focus. */
    LIST_DIALOG_ON_ROW_FOCUS_OUT = 9,
    /** The dialog shows its rows: list_dialog_ready. */
    LIST_DIALOG_ON_READY = 12,
};

/** How a dialog lays its rows out. */
enum list_dialog_style
{
    /** As ps3_savedata_plugin opens its selection list (its 0x20e8c). */
    LIST_DIALOG_SAVES = 0,
    /**
     * As ps3_savedata_plugin opens its destination chooser, "selection_dst_dialog" (0x14d90): the
     * rows sit further left.
     */
    LIST_DIALOG_DESTINATIONS = 0x1c0,
};

/** A key's callback: the focused row's data, explore_plugin's own, and the dialog's user word. */
typedef void (*list_dialog_key)(void *item_data, void *user, void *unused);
/**
 * A row's focus callback: the row's data first and its PhXmItem fourth, as ps3_savedata_plugin's
 * 0x21ab8 and 0x21930 take them (r3, r6); what comes between is not traced and not read.
 */
typedef void (*list_dialog_row_focus)(void *item_data, void *untraced, void *untraced_too,
                                      void *item);
/**
 * A row's widget goes: the row's built part, which is let go through its own vtable +0x10 with the
 * PhXmItem, third, and that PhXmItem fourth, as ps3_savedata_plugin's 0x20600 takes them (r5, r6).
 */
typedef void (*list_dialog_row_gone)(void *untraced, void *untraced_too, void *built, void *item);
/** The ready callback, which gets the dialog's user word last; it returns 1 to go on. */
typedef int (*list_dialog_ready)(int unused, void *unused_too, void *user);

/**
 * The most addresses a dialog's rows come from, as the Saved Data Utility's chooser has several.
 */
#define LIST_DIALOG_URIS 2

/**
 * What an open dialog shows and calls. explore_plugin keeps pointers into it, so it must stay
 * where it is until the dialog is closed. A callback explore_plugin queued before the close may
 * still come after it, with the user word: what that names must outlive the close too
 * (batch_flow_end).
 */
typedef struct
{
    /** The callbacks' descriptors by place (enum list_dialog_callback); 0 when not set. */
    uint32_t callbacks[LIST_DIALOG_CALLBACKS];
    /**
     * The addresses of the rows, in their order: an XMB list's, such as
     * "xmb://localhost/<file>#<view>", or a system source's, such as "user://localhost/users".
     */
    const char *uris[LIST_DIALOG_URIS];
    /** How many of uris are used. */
    uint32_t uri_count;
} list_dialog_source;

/**
 * Sets one of a source's callbacks.
 * @param source the source
 * @param place the callback's place
 * @param callback a function of the type the place takes (list_dialog_key and the others)
 */
void list_dialog_set_callback(list_dialog_source *source, enum list_dialog_callback place,
                              const void *callback);

/**
 * Opens a dialog.
 * @param name the dialog's own name, which closes it and finds its list
 * @param style how the dialog lays its rows out
 * @param source what the dialog shows and calls; it must stay until the dialog is closed
 * @param user handed back to every callback
 * @return 1 when explore_plugin opened it, else 0
 */
int list_dialog_open(const char *name, enum list_dialog_style style,
                     const list_dialog_source *source, void *user);

/**
 * Closes a dialog; nothing happens when none of the name is open.
 * @param name the dialog's name
 */
void list_dialog_close(const char *name);

/**
 * An open dialog's PhXmList.
 * @param name the dialog's name
 * @return the list; NULL when none of the name is open
 */
void *list_dialog_list(const char *name);

/**
 * Sets an open dialog's alpha at once, its rows' too; nothing happens when none is open.
 * @param name the dialog's name
 * @param alpha the alpha, 0 to 1
 */
void list_dialog_set_alpha(const char *name, float alpha);

/**
 * Fades an open dialog in or out, its rows too; nothing happens when none is open.
 * @param name the dialog's name
 * @param shown 1 to fade in, 0 to fade out
 * @param milliseconds the fade's length
 */
void list_dialog_fade(const char *name, int shown, float milliseconds);

/** Gives the open dialog the input again, which a page opened over it took. */
void list_dialog_refocus(void);

#endif
