// SPDX-License-Identifier: GPL-3.0-or-later
#include "sdu_menu.h"

#include <stddef.h>

#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "destination.h"
#include "row_index_record.h"
#include "sys_prx_for_user.h"

/**
 * @name The rows' ids and actions
 * As explore_plugin's table holds them (4.82/4.88, ELF addresses).
 * @{
 */
#define ID_COPY 0x0
#define ID_DELETE 0x1
#define ID_INFORMATION 0x2
#define ID_SORT 0x3
#define ID_GROUP 0x8
#define ID_COPY_MULTIPLE 0xb
#define ID_DELETE_MULTIPLE 0xc
#define ACTION_COPY 0x2a7f7cu
#define ACTION_DELETE 0x2a883cu
#define ACTION_INFORMATION 0x2a8514u
#define ACTION_SORT 0x2a836cu
#define ACTION_GROUP 0x2a854cu
#define ACTION_COPY_MULTIPLE 0x2a7f84u
#define ACTION_DELETE_MULTIPLE 0x2a8834u
/** @} */
/**
 * @name The system's texts of the copies without the PlayStation Plus mark
 * As explore_plugin's table has them for a USB device's saves.
 * @{
 */
#define LABEL_COPY "msg_copy"
#define LABEL_COPY_MULTIPLE "msg_copy_plural"
/** @} */
/** What every XMB list's URL holds; a query's does not. */
#define XMB_SCHEME "xmb://"
/** Segment 0 of the Saved Data Utility, an XMB list inside it (explore_plugin's ELF 0x193c10). */
#define ONLINE_STORAGE_LIST "#seg_sdplus"

/** A row the table is traced to hold. */
typedef struct
{
    sdu_menu_row row; ///< The row's id and action.
    uint8_t hidden;   ///< Nonzero for the system's deletes, which the Local Storage folder hides.
} traced_row;

static const traced_row kTraced[] = {
    {{ID_COPY, ACTION_COPY}, 0},
    {{ID_DELETE, ACTION_DELETE}, 1},
    {{ID_INFORMATION, ACTION_INFORMATION}, 0},
    {{ID_SORT, ACTION_SORT}, 0},
    {{ID_GROUP, ACTION_GROUP}, 0},
    {{ID_COPY_MULTIPLE, ACTION_COPY_MULTIPLE}, 0},
    {{ID_DELETE_MULTIPLE, ACTION_DELETE_MULTIPLE}, 1},
};

/** The traced row a row of the table is; NULL when none. */
static const traced_row *traced(const sdu_menu_row *row)
{
    for (size_t i = 0; i < sizeof kTraced / sizeof kTraced[0]; ++i)
    {
        if (kTraced[i].row.id == row->id && kTraced[i].row.action == row->action)
        {
            return &kTraced[i];
        }
    }
    return NULL;
}

int sdu_menu_shown(const sdu_menu_row *rows, int count, int *shown)
{
    if (count < 0 || count > SDU_MENU_ROWS_MAX)
    {
        return -1;
    }
    int shown_count = 0;
    for (int i = 0; i < count; ++i)
    {
        const traced_row *row = traced(&rows[i]);
        if (row == NULL)
        {
            return -1;
        }
        if (!row->hidden)
        {
            shown[shown_count++] = i;
        }
    }
    return shown_count;
}

enum sdu_menu_role sdu_menu_role(const sdu_menu_row *row)
{
    return row->id == ID_COPY && row->action == ACTION_COPY ? SDU_MENU_COPY
           : row->id == ID_COPY_MULTIPLE && row->action == ACTION_COPY_MULTIPLE
               ? SDU_MENU_COPY_MULTIPLE
               : SDU_MENU_SYSTEM;
}

const char *sdu_menu_label(const sdu_menu_row *row, const char *table_label)
{
    switch (sdu_menu_role(row))
    {
    case SDU_MENU_COPY:
        return LABEL_COPY;
    case SDU_MENU_COPY_MULTIPLE:
        return LABEL_COPY_MULTIPLE;
    default:
        return table_label;
    }
}

int sdu_menu_has_arrow(const sdu_menu_row *row)
{
    return row->action == ACTION_SORT || row->action == ACTION_GROUP;
}

int sdu_menu_default_place(const int *shown, int shown_count, int row)
{
    if (row < 0)
    {
        return row;
    }
    for (int i = 0; i < shown_count; ++i)
    {
        if (shown[i] >= row)
        {
            return i;
        }
    }
    return shown_count - 1;
}

enum sdu_menu_list sdu_menu_list_of(const char *url)
{
    if (csu_text_contains(url, CSU_FOLDER_LIST))
    {
        return SDU_MENU_LIST_INSTANCE;
    }
    return csu_text_contains(url, XMB_SCHEME) && !csu_text_contains(url, ONLINE_STORAGE_LIST)
               ? SDU_MENU_LIST_OTHER
               : SDU_MENU_LIST_QUERY;
}

/** Whether a field holds nothing a record escapes: a tab, a line break, a backslash. */
static int plain(const char *text)
{
    for (; *text != '\0'; ++text)
    {
        if (*text == '\t' || *text == '\n' || *text == '\r' || *text == '\\')
        {
            return 0;
        }
    }
    return 1;
}

int sdu_menu_on_usb(const char *folder)
{
    destination where;
    return folder != NULL && destination_of_savedata(folder, &where) &&
           where.kind == DESTINATION_USB;
}

size_t sdu_menu_target_record(enum sdu_menu_role role, const sdu_menu_save *save, char *record,
                              size_t room)
{
    const char kind[] = {ROW_INDEX_RECORD_LOCAL, '\0'};
    const char action[] = {role == SDU_MENU_COPY ? ROW_INDEX_RECORD_LOCAL_COPY
                                                 : ROW_INDEX_RECORD_LOCAL_COPY_MULTIPLE,
                           '\0'};
    const char *device = save->device != NULL && plain(save->device) ? save->device : "";
    const char *const fields[] = {action, save->name, save->folder, save->query, device};
    if (role == SDU_MENU_SYSTEM || save->name == NULL || save->name[0] == '\0' ||
        save->folder == NULL || save->folder[0] == '\0' || save->query == NULL)
    {
        return 0;
    }
    size_t needed = _sys_strlen(kind);
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i)
    {
        if (!plain(fields[i]))
        {
            return 0;
        }
        needed += 1 + _sys_strlen(fields[i]);
    }
    if (needed >= room)
    {
        return 0;
    }
    size_t length = csu_text_append(record, 0, room, kind);
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i)
    {
        length = csu_text_append(record, length, room, "\t");
        length = csu_text_append(record, length, room, fields[i]);
    }
    return length;
}
