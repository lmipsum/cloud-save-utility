// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The row the save menu acts on, which the launcher leaves in CSU_MENU_TARGET before it loads the
 * menu's view: where the row's list is, the view that list shows (its sort's and group's letters,
 * '-' when not known), the list folder whose index has the row (csu_paths.h), a tab, then the
 * row's record from the app's index as it is there (row_index_record.h). It stays while the menu or
 * one of its pages is open, and the menu reads the folder's lists for it (save_batch.h).
 */

#ifndef CSU_MENU_TARGET_H
#define CSU_MENU_TARGET_H

#include <stddef.h>
#include <stdint.h>

#include "csu_paths.h"
#include "row_index_record.h"
#include "xmb_view.h"

/** Room, in bytes, for the target's list folder and its NUL. */
#define MENU_TARGET_FOLDER_BYTES (CSU_LIST_FOLDER_LENGTH + 1)

/** Where the row's list is, which decides what the list's view can change there. */
enum menu_place
{
    /** The saves in the cloud: their order and their folders per game. */
    MENU_PLACE_CLOUD = 'C',
    /** A game's folder of saves, one of the folders per game: grouping them all leaves it. */
    MENU_PLACE_GAME_FOLDER = 'F',
    /** Not known: only the order, kept for the app without changing the list. */
    MENU_PLACE_OTHER = '-',
};

/** What the menu's levels need of the target: where the row's list is, its view, the row's kind. */
typedef struct
{
    /** Where the row's list is. */
    enum menu_place place;
    /** The view the list shows; XMB_VIEW_UNKNOWN letters when its file does not tell. */
    xmb_view shown;
    /** The record's kind (row_index_record.h). */
    char kind;
    /**
     * Whether the row's save folder name, or its game's ID, is one a save folder's name can be or
     * start with: the row's own actions take no other (save_folder_name.h).
     */
    uint8_t acts;
} menu_head;

/** The target as read: its head, and its record's fields, unescaped. */
typedef struct
{
    /** The file's text on the VSH's heap, which the fields point into. */
    char *text;
    /** The target's head. */
    menu_head head;
    /** The record's fields, unescaped, pointing into text. */
    const char *fields[ROW_INDEX_RECORD_FIELDS_MAX];
    /** How many of fields the record has. */
    int field_count;
} menu_target;

/**
 * Leaves the target for the menu's view: writes CSU_MENU_TARGET anew, or deletes it when the write
 * fails. Called by the launcher before it loads the view.
 * @param place where the row's list is
 * @param shown the view the row's list shows; XMB_VIEW_UNKNOWN letters when not known
 * @param folder the list folder whose index has the row, CSU_LIST_FOLDER_LENGTH bytes ending in a
 *        slash
 * @param record the row's record, NUL-ended, as the index has it
 * @return 1 when it was written; 0 as well for a folder of another length
 */
int menu_target_write(enum menu_place place, xmb_view shown, const char *folder,
                      const char *record);

/**
 * Whether the target is the one menu_target_write leaves for these.
 * @param place as for menu_target_write
 * @param shown as for menu_target_write
 * @param folder as for menu_target_write
 * @param record as for menu_target_write
 * @return 1 when it is; 0 when not, or when there is no target
 */
int menu_target_is(enum menu_place place, xmb_view shown, const char *folder, const char *record);

/**
 * The list folder whose index has the target's row.
 * @param folder receives it, NUL-ended; MENU_TARGET_FOLDER_BYTES
 * @return 1 when the target is there and holds one
 */
int menu_target_folder(char *folder);

/**
 * Reads the target's head, without its fields.
 * @param head receives the head
 * @return 1 when the target is there and its kind a record's, else 0
 */
int menu_target_peek(menu_head *head);

/**
 * Reads the whole target. Its text is on the VSH's heap: menu_target_free gives it back.
 * @param target receives the target; its text NULL when nothing is read
 * @return 1 when the target is there and its record a valid one; 0, with nothing left to free,
 *         when not
 */
int menu_target_read(menu_target *target);

/**
 * Frees what menu_target_read took; a target freed already, or never read, stays so.
 * @param target the target
 */
void menu_target_free(menu_target *target);

/**
 * One of the record's fields.
 * @param target a target menu_target_read read
 * @param field the field (enum row_index_record_field)
 * @return the field, unescaped; "" when the record has none there
 */
const char *menu_target_field(const menu_target *target, int field);

#endif
