// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A record of the app's row index (CSU_ROWS_FILE_NAME), as its xmbRowsFile describes it: a line per
 * XMB row, its fields separated by tabs, a backslash, a tab and a line break in a field written as
 * "\\", "\t" and "\n".
 *   C, key, (empty), (empty), description
 *   G, key, game ID, title, description, number of saves
 *   S, key, save folder's name, title, description, subtitle, stored, size, detail, game ID, icon
 * The title, the description and a save's icon are the row's own, as the XMB shows them: the icon
 * is an absolute path to its file, as the row's "icon" has it, or the name of explore_plugin's
 * texture, as its "icon_rsc" has it. A save's record may end before its icon, which is not known
 * then. The saves in the cloud's row (C) is found by its key, as the index keeps no title of it.
 * One more kind is never in the index: the save menu's target for a save of the console's own,
 * which the system's Saved Data Utility lists in the Local Storage folder (sdu_options_hook.h):
 *   L, action, save folder's name, savedata folder, query of its saves, device's title
 * The action is Copy's or Copy Multiple's letter; the savedata folder is the save's own, the
 * logged-in user's or a USB device's PS3/SAVEDATA; the query lists the saves in the system's
 * database as the save's own list does, for Copy Multiple's selection; the device's title, empty
 * when not known, names a USB device as the Saved Data Utility does.
 */

#ifndef CSU_ROW_INDEX_RECORD_H
#define CSU_ROW_INDEX_RECORD_H

#include <stddef.h>

/**
 * @name The first field: the record's kind
 * The saves in the cloud's row, a game's folder, a save in the cloud, or the save menu's target of
 * a save of the console's own.
 * @{
 */
#define ROW_INDEX_RECORD_CLOUD 'C'
#define ROW_INDEX_RECORD_GAME 'G'
#define ROW_INDEX_RECORD_SAVE 'S'
#define ROW_INDEX_RECORD_LOCAL 'L'
/** @} */

/**
 * A record's fields, by their place; a game's and a save's share the first five places, a save
 * in the cloud's and one of the console's own their save folder's name.
 */
enum row_index_record_field
{
    ROW_INDEX_RECORD_FIELD_KIND = 0,
    ROW_INDEX_RECORD_FIELD_KEY = 1,
    ROW_INDEX_RECORD_FIELD_TITLE = 3,
    ROW_INDEX_RECORD_FIELD_INFO = 4,
    ROW_INDEX_RECORD_FIELD_GAME_ID = 2,
    ROW_INDEX_RECORD_FIELD_COUNT = 5,
    ROW_INDEX_RECORD_FIELD_SAVE_NAME = 2,
    ROW_INDEX_RECORD_FIELD_SUBTITLE = 5,
    ROW_INDEX_RECORD_FIELD_UPDATED = 6,
    ROW_INDEX_RECORD_FIELD_SIZE = 7,
    ROW_INDEX_RECORD_FIELD_DETAIL = 8,
    ROW_INDEX_RECORD_FIELD_SAVE_GAME_ID = 9,
    ROW_INDEX_RECORD_FIELD_SAVE_ICON = 10,
    ROW_INDEX_RECORD_FIELD_LOCAL_ACTION = 1,
    ROW_INDEX_RECORD_FIELD_LOCAL_FOLDER = 3,
    ROW_INDEX_RECORD_FIELD_LOCAL_QUERY = 4,
    ROW_INDEX_RECORD_FIELD_LOCAL_DEVICE = 5,
};

/** @name An L record's actions @{ */
#define ROW_INDEX_RECORD_LOCAL_COPY 'c'
#define ROW_INDEX_RECORD_LOCAL_COPY_MULTIPLE 'm'
/** @} */

/** @name A record's fields by its kind; a record with fewer is not one @{ */
#define ROW_INDEX_RECORD_CLOUD_FIELDS 5
#define ROW_INDEX_RECORD_GAME_FIELDS 6
#define ROW_INDEX_RECORD_SAVE_FIELDS 10
#define ROW_INDEX_RECORD_LOCAL_FIELDS 6
/** @} */
/** The most fields a record has: a save's with its icon. */
#define ROW_INDEX_RECORD_FIELDS_MAX (ROW_INDEX_RECORD_FIELD_SAVE_ICON + 1)

/**
 * The fields of a record [line, end), escaped as in the file, without changing it.
 * @param line the record's first byte
 * @param end past the record's last byte
 * @param starts receives each field's start
 * @param ends receives each field's end
 * @param room starts' and ends' places
 * @return the record's field count, at most room
 */
int row_index_record_fields(const char *line, const char *end, const char **starts,
                            const char **ends, int room);

/**
 * Whether an escaped field [from, end) is a plain text once unescaped. Carriage returns are left
 * out of both, as the XMB's item text and the app may end their lines differently.
 */
int row_index_record_field_equals(const char *from, const char *end, const char *plain);

/**
 * Splits a NUL-ended record into its fields in place, unescaped and each NUL-ended.
 * @param line the record; changed
 * @param fields receives each field
 * @param room fields' places
 * @return the record's field count, at most room
 */
int row_index_record_split(char *line, const char **fields, int room);

/**
 * Whether a record's kind and field count make it the saves in the cloud's, a game's, a save in
 * the cloud's or the target of a save of the console's own.
 */
int row_index_record_valid(char kind, int field_count);

/** Whether a kind is one of a record's, whatever its fields. */
int row_index_record_kind_known(char kind);

/** Whether rows of a kind are found by their keys alone, the index keeping no title of theirs. */
int row_index_record_found_by_key(char kind);

/**
 * Whether a save's icon field is its file's path, not the name of explore_plugin's texture.
 * @param icon the field, unescaped; not NULL
 * @return 1 for a path; 0 for a texture's name, or an empty field
 */
int row_index_record_icon_is_file(const char *icon);

#endif
