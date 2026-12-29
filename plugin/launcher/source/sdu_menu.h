// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The Options menu of a save of the system's Saved Data Utility as the Local Storage folder shows
 * it (sdu_options_hook.h). explore_plugin (4.82/4.88) keeps the menu's rows in its table at ELF
 * 0x284e50: per level the upper rows, their count and default, then the lower rows', 0x18 bytes; a
 * row is {id, text label, action, result code, result action}, 20 bytes. Its first level is set
 * anew for each open by the save's place (0x11d918): on the user's saves Delete Multiple, Copy
 * Multiple, Sort By, Group Content above and Copy, Delete, Information below; on a USB device's
 * Delete Multiple and Copy Multiple above. The Local Storage folder shows these rows but the
 * deletes, the two copies being the app's, to the cloud, under the system's "Copy Multiple" and
 * "Copy". The hook tells the folder's lists by their URLs, and leaves a copy's save as an L record
 * for the save menu (row_index_record.h).
 */

#ifndef CSU_SDU_MENU_H
#define CSU_SDU_MENU_H

#include <stddef.h>
#include <stdint.h>

/** The most rows of a list of the first level: the system's have four at most. */
#define SDU_MENU_ROWS_MAX 8

/** A row of the table, as traced. */
typedef struct
{
    uint32_t id;     ///< The row's id, its first word.
    uint32_t action; ///< Its action's ELF address (the run-time address less explore_data_delta).
} sdu_menu_row;

/** What a shown row is. */
enum sdu_menu_role
{
    /** One of the system's, which acts as the system's. */
    SDU_MENU_SYSTEM,
    /** The app's Copy, to the cloud, in the system's Copy's place. */
    SDU_MENU_COPY,
    /** The app's Copy Multiple, to the cloud, in the system's Copy Multiple's place. */
    SDU_MENU_COPY_MULTIPLE,
};

/**
 * The rows a list of the first level shows, in their order: the table's, but the deletes.
 * @param rows the list's rows in the table
 * @param count the rows' count
 * @param shown receives each shown row's place in rows; room for SDU_MENU_ROWS_MAX
 * @return how many show; -1 when a row is none of the traced ones, or the rows are too many
 */
int sdu_menu_shown(const sdu_menu_row *rows, int count, int *shown);

/** What a row of the table shows as: SDU_MENU_SYSTEM for any row but the two copies. */
enum sdu_menu_role sdu_menu_role(const sdu_menu_row *row);

/**
 * The label of a shown row's text among explore_plugin's strings: the table's, but for the app's
 * copies. The table's copies of the user's saves are labelled "msg_copy_psplus_with_icon" and
 * "msg_copy_plural_psplus_with_icon", texts that end in the PlayStation Plus mark, as Online
 * Storage is one of their destinations; the app's copies go to its own cloud, so they show the
 * system's plain "msg_copy" and "msg_copy_plural", as the table's copies of a USB device's saves
 * do.
 * @param row the row
 * @param table_label the label the table has for the row
 * @return a constant label for the app's copies, else table_label
 */
const char *sdu_menu_label(const sdu_menu_row *row, const char *table_label);

/** Whether a row opens a submenu, which its arrow tells: Sort By and Group Content. */
int sdu_menu_has_arrow(const sdu_menu_row *row);

/**
 * The default row's place among the shown ones: a hidden default gives the focus to the next row
 * that shows, as if it were not there, or to the last shown row when none follows.
 * @param shown each shown row's place in the table (sdu_menu_shown)
 * @param shown_count how many rows show
 * @param row the default's place in the table; -1 for none, which stays
 * @return -1 when no row shows
 */
int sdu_menu_default_place(const int *shown, int shown_count, int row);

/** What one of explore_plugin's lists is, by its URL. */
enum sdu_menu_list
{
    /** One of explore_plugin's queries, as inside the Saved Data Utility. */
    SDU_MENU_LIST_QUERY,
    /** The app's folder row's list, on which the Local Storage row is (the app's XmbLists). */
    SDU_MENU_LIST_INSTANCE,
    /** Another XMB list; the Saved Data Utility's own Online Storage is none. */
    SDU_MENU_LIST_OTHER,
};

/** What a list is, by its URL. */
enum sdu_menu_list sdu_menu_list_of(const char *url);

/**
 * Whether a savedata folder is a USB device's, as destination_of_savedata tells it.
 * @param folder NULL for none
 */
int sdu_menu_on_usb(const char *folder);

/** A save one of the app's copies is asked for, as its row and its list tell it. */
typedef struct
{
    /** Its folder's name. */
    const char *name;
    /** Its savedata folder. */
    const char *folder;
    /** The query of its list; "" when not known. */
    const char *query;
    /** The title of the USB device it is on (sdu_menu_on_usb); NULL when not known. */
    const char *device;
} sdu_menu_save;

/**
 * The save menu's target for one of the app's copies, an L record: "L", the action, the save's
 * folder name, its savedata folder, the query of its list and its device's title, tab-separated. A
 * title with what a record escapes is left out, as one not known: the device is named by its
 * number then.
 * @param role SDU_MENU_COPY or SDU_MENU_COPY_MULTIPLE
 * @param save the save and its list
 * @param record receives the record, NUL-ended
 * @param room record's bytes
 * @return its length; 0 when the name or the folder is missing, another field holds what a record
 * escapes, or the record does not fit
 */
size_t sdu_menu_target_record(enum sdu_menu_role role, const sdu_menu_save *save, char *record,
                              size_t room);

#endif
