// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The row index and a view's file are read a line at a time (file_lines.h), twice: once to count
 * the saves kept and their texts' bytes, once to copy them into a batch of exactly that size. Both
 * are of the list folder of the menu's target, whose row the menu acts on (menu_target.h), or,
 * without a target, the logged-in user's (user_lists.h); a view's file holds every view of its
 * sort, of which only the view's own lines are read.
 */
#include "save_batch.h"

#include <stddef.h>

#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "file_lines.h"
#include "menu_target.h"
#include "row_index_record.h"
#include "save_folder_name.h"
#include "sys_prx_for_user.h"
#include "user_lists.h"
#include "vsh_types.h"
#include "xmb_view.h"

/** @name A row's save folder name in a view's file, as the app's XmbLists writes it @{ */
#define NAME_START "<Pair key=\"Ps3SaveData:Common.fileName\"><String>"
#define NAME_START_BYTES (sizeof NAME_START - 1)
#define NAME_END '<'
#define NAME_BYTES (SAVE_FOLDER_NAME_MAX + 1)
/** @} */
/**
 * @name Where a view starts in a view's file, its id and a quote after it, and where it ends
 * @{
 */
#define VIEW_START "<View id=\""
#define VIEW_START_BYTES (sizeof VIEW_START - 1)
#define VIEW_ID_END '"'
#define VIEW_END "</View>"
/** @} */
/**
 * @name A size text's unit after its number: MB for this letter, else KB (the app's SizeText)
 * @{
 */
#define MEGABYTE_UNIT 'M'
#define KILOBYTES_PER_MEGABYTE 1024
/** @} */
/** The texts a save of a batch keeps. */
#define SAVE_TEXTS 5
/** Not a place in a batch. */
#define NO_PLACE (-1)

/** The view of a file whose lines a read takes, and whether the read is in it. */
typedef struct
{
    const char *view_id;
    uint8_t in_view;
} view_section;

/** A save folder name of a view, with its place in the view. */
typedef struct
{
    char name[NAME_BYTES];
    uint32_t place;
} view_name;

/** A view's save folder names, sorted by name once all are read, each with its place. */
typedef struct
{
    view_section section;
    uint32_t count;
    uint32_t room;
    view_name *names;
} view_names;

/** A pass over the row index: which saves it keeps, and, on the second, the batch they go in. */
typedef struct
{
    /** One save's name, one game's ID, a view, or every save: what is kept. */
    const char *name;
    const char *game_id;
    const view_names *view;
    uint8_t all;
    /** The saves kept so far, and the bytes their texts take with their NULs. */
    uint32_t kept;
    size_t text_bytes;
    /** NULL on the first pass; on the second, the batch and where its next text goes. */
    save_batch *batch;
    char *text;
    char *text_end;
} index_pass;

/** Where a text first is in [from, end); NULL when it is not there. */
static const char *find_text(const char *from, const char *end, const char *text)
{
    for (; from < end; ++from)
    {
        size_t i = 0;
        while (text[i] != '\0' && from + i < end && from[i] == text[i])
        {
            ++i;
        }
        if (text[i] == '\0')
        {
            return from;
        }
    }
    return NULL;
}

/** A size in KB from its text, "<n> KB" or "<n> MB". */
static uint32_t size_kilobytes(const char *size)
{
    uint32_t number = 0;
    while (*size >= '0' && *size <= '9')
    {
        number = number * 10 + (uint32_t)(*size++ - '0');
    }
    while (*size == ' ')
    {
        ++size;
    }
    return *size == MEGABYTE_UNIT ? number * KILOBYTES_PER_MEGABYTE : number;
}

/**
 * Follows a line of a view's file: a view's start or end, or a line of the view.
 * @return 1 for a line of the section's view, between its start and its end
 */
static int line_in_view(view_section *section, const char *line, size_t length)
{
    const char *end = line + length;
    const char *start = find_text(line, end, VIEW_START);
    if (start != NULL)
    {
        const char *id = start + VIEW_START_BYTES;
        const size_t id_length = _sys_strlen(section->view_id);
        section->in_view = (size_t)(end - id) > id_length &&
                           csu_text_equals_n(id, id_length, section->view_id) &&
                           id[id_length] == VIEW_ID_END;
        return 0;
    }
    if (find_text(line, end, VIEW_END) != NULL)
    {
        section->in_view = 0;
    }
    return section->in_view;
}

/** What a count of a view's names is at. */
typedef struct
{
    view_section section;
    uint32_t count;
} view_count;

/**
 * The save folder name a line of a view's file holds, NUL-ended in place.
 * @return NULL when the line holds none; else the name, or "" when it is not one a save folder
 *         can have
 */
static const char *line_name(char *line, size_t length)
{
    char *name = (char *)find_text(line, line + length, NAME_START);
    if (name == NULL)
    {
        return NULL;
    }
    name += NAME_START_BYTES;
    size_t name_length = 0;
    while (name[name_length] != '\0' && name[name_length] != NAME_END)
    {
        ++name_length;
    }
    if (name[name_length] != NAME_END || !save_folder_name_valid(name, name_length))
    {
        return "";
    }
    name[name_length] = '\0';
    return name;
}

/**
 * Counts the names of a view of its file; a name no save folder can have stops the read, as does a
 * line too long to read (file_lines.h), which may hold a name the list shows.
 */
static int count_name(char *line, size_t length, void *data)
{
    view_count *view = (view_count *)data;
    if (line == NULL)
    {
        return 0;
    }
    if (!line_in_view(&view->section, line, length))
    {
        return 1;
    }
    const char *name = line_name(line, length);
    view->count += name != NULL;
    return name == NULL || name[0] != '\0';
}

/** Keeps the names of a view of its file, in order; more than were counted means a changed file. */
static int store_name(char *line, size_t length, void *data)
{
    view_names *view = (view_names *)data;
    if (line == NULL)
    {
        return 0;
    }
    if (!line_in_view(&view->section, line, length))
    {
        return 1;
    }
    const char *name = line_name(line, length);
    if (name == NULL)
    {
        return 1;
    }
    if (name[0] == '\0' || view->count == view->room)
    {
        return 0;
    }
    view_name *kept = &view->names[view->count];
    csu_text_append(kept->name, 0, NAME_BYTES, name);
    kept->place = view->count++;
    return 1;
}

/**
 * Two view names' order for the sort: by name, then by place, so that the order is the same
 * whatever the sort does with names that are equal.
 */
static int name_order(const void *a, const void *b)
{
    const view_name *first = (const view_name *)a;
    const view_name *second = (const view_name *)b;
    const int order = _sys_strcmp(first->name, second->name);
    if (order != 0)
    {
        return order;
    }
    return first->place < second->place ? -1 : first->place > second->place;
}

/**
 * The names of a view's file with their places, sorted by name, on the VSH's heap (vsh_delete the
 * names).
 * @return 0 when the file cannot be read, names none, or names one no save folder can have
 */
static int read_view_names(const char *view_id, view_names *view)
{
    char path[SAVE_BATCH_VIEW_FILE_BYTES];
    view_count counted = {{view_id, 0}, 0};
    if (save_batch_view_file(view_id, path, sizeof path) == 0 ||
        !file_lines_read(path, count_name, &counted) || counted.count == 0)
    {
        return 0;
    }
    const uint32_t count = counted.count;
    view->names = (view_name *)vsh_new(count * sizeof(view_name));
    if (view->names == NULL)
    {
        return 0;
    }
    view->section.view_id = view_id;
    view->section.in_view = 0;
    view->room = count;
    view->count = 0;
    if (!file_lines_read(path, store_name, view) || view->count != count)
    {
        vsh_delete(view->names);
        return 0;
    }
    _sys_qsort(view->names, count, sizeof(view_name), name_order);
    return 1;
}

/** Where in its view a save of a name is; NO_PLACE when the view has none of it. */
static int32_t view_place(const view_names *view, const char *name)
{
    uint32_t low = 0;
    uint32_t high = view->count;
    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;
        const int order = _sys_strcmp(view->names[middle].name, name);
        if (order == 0)
        {
            return (int32_t)view->names[middle].place;
        }
        if (order < 0)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }
    return NO_PLACE;
}

/** Where in the batch a save goes; NO_PLACE when the pass does not keep it. */
static int32_t batch_place(const index_pass *pass, const char *name, const char *game_id)
{
    if (pass->view != NULL)
    {
        return view_place(pass->view, name);
    }
    // No action is for a save of a name no save folder can have (save_folder_name.h).
    const int kept =
        (pass->all || (pass->name != NULL ? _sys_strcmp(name, pass->name) == 0
                                          : _sys_strcmp(game_id, pass->game_id) == 0)) &&
        save_folder_name_valid(name, _sys_strlen(name));
    return kept ? (int32_t)pass->kept : NO_PLACE;
}

/** Copies a text to the batch's next text; NULL when the batch has no room left for it. */
static const char *copy_text(index_pass *pass, const char *text)
{
    const size_t bytes = _sys_strlen(text) + 1;
    if ((size_t)(pass->text_end - pass->text) < bytes)
    {
        return NULL;
    }
    char *copy = pass->text;
    csu_text_append(copy, 0, bytes, text);
    pass->text += bytes;
    return copy;
}

/**
 * A save record's icon field.
 * @param fields the record's fields
 * @param count the record's field count
 * @return the field; empty when the record ends before it
 */
static const char *icon_field(const char *const *fields, int count)
{
    return count > ROW_INDEX_RECORD_FIELD_SAVE_ICON ? fields[ROW_INDEX_RECORD_FIELD_SAVE_ICON] : "";
}

/**
 * Fills a batch's save from a record's fields.
 * @param pass the pass, whose batch takes the save's texts
 * @param save the batch's save to fill
 * @param fields the record's fields
 * @param count the record's field count
 * @return 1 when filled; 0 when the batch has no room for its texts
 */
static int fill_save(index_pass *pass, batch_save *save, const char *const *fields, int count)
{
    save->name = copy_text(pass, fields[ROW_INDEX_RECORD_FIELD_SAVE_NAME]);
    save->title = copy_text(pass, fields[ROW_INDEX_RECORD_FIELD_TITLE]);
    save->updated = copy_text(pass, fields[ROW_INDEX_RECORD_FIELD_UPDATED]);
    save->size = copy_text(pass, fields[ROW_INDEX_RECORD_FIELD_SIZE]);
    save->icon = copy_text(pass, icon_field(fields, count));
    save->kilobytes = save->size != NULL ? size_kilobytes(save->size) : 0;
    // A save of one name or one game is the action's; a view's saves wait for the user's ticks.
    save->selected = pass->view == NULL;
    return save->name != NULL && save->title != NULL && save->updated != NULL &&
           save->size != NULL && save->icon != NULL;
}

/**
 * A line of the row index split into its fields in place, when it is a save's record.
 * @return the record's field count; 0 for another record, or none
 */
static int save_record(char *line, const char **fields)
{
    const int count = row_index_record_split(line, fields, ROW_INDEX_RECORD_FIELDS_MAX);
    const char *kind = fields[ROW_INDEX_RECORD_FIELD_KIND];
    return kind[0] == ROW_INDEX_RECORD_SAVE && kind[1] == '\0' &&
                   row_index_record_valid(ROW_INDEX_RECORD_SAVE, count)
               ? count
               : 0;
}

/** Takes a record of the row index: counts or copies it when it is a save the pass keeps. */
static int on_record(char *line, size_t length, void *data)
{
    (void)length;
    index_pass *pass = (index_pass *)data;
    const char *fields[ROW_INDEX_RECORD_FIELDS_MAX];
    // A line too long to read (file_lines.h) is no record the app writes.
    const int count = line != NULL ? save_record(line, fields) : 0;
    if (count == 0)
    {
        return 1;
    }
    const int32_t place = batch_place(pass, fields[ROW_INDEX_RECORD_FIELD_SAVE_NAME],
                                      fields[ROW_INDEX_RECORD_FIELD_SAVE_GAME_ID]);
    if (place == NO_PLACE)
    {
        return 1;
    }
    ++pass->kept;
    if (pass->batch == NULL)
    {
        const char *const texts[SAVE_TEXTS] = {
            fields[ROW_INDEX_RECORD_FIELD_SAVE_NAME], fields[ROW_INDEX_RECORD_FIELD_TITLE],
            fields[ROW_INDEX_RECORD_FIELD_UPDATED], fields[ROW_INDEX_RECORD_FIELD_SIZE],
            icon_field(fields, count)};
        for (int i = 0; i < SAVE_TEXTS; ++i)
        {
            pass->text_bytes += _sys_strlen(texts[i]) + 1;
        }
        return 1;
    }
    // A save the index has twice, or one the first pass did not count, means a changed index.
    if ((uint32_t)place >= pass->batch->count || pass->batch->saves[place].name != NULL)
    {
        return 0;
    }
    return fill_save(pass, &pass->batch->saves[place], fields, count);
}

/**
 * A file of the list folder the menu reads: the target's, or without one the logged-in user's.
 * @param name the file's name
 * @param path receives the file's path, NUL-ended
 * @param room the bytes path has
 * @return the path's length; 0 when no folder is known or it does not fit
 */
static size_t list_path(const char *name, char *path, size_t room)
{
    char folder[MENU_TARGET_FOLDER_BYTES];
    if (!menu_target_folder(folder))
    {
        return user_lists_path(name, path, room);
    }
    const size_t length = csu_text_append(path, csu_text_append(path, 0, room, folder), room, name);
    return length == CSU_LIST_FOLDER_LENGTH + _sys_strlen(name) ? length : 0;
}

/**
 * The saves of the row index a pass keeps, in a batch of exactly their size.
 * @param count the saves the batch is to have; 0 for as many as the index has
 * @param none_kept whether a batch without saves is made when the index has none of them
 */
static save_batch *read_saves(index_pass *pass, uint32_t count, int none_kept)
{
    char rows[USER_LISTS_ROWS_PATH_BYTES];
    if (list_path(CSU_ROWS_FILE_NAME, rows, sizeof rows) == 0 ||
        !file_lines_read(rows, on_record, pass))
    {
        csu_log("row index not read");
        return NULL;
    }
    if (count == 0)
    {
        count = pass->kept;
    }
    if ((count == 0 && !none_kept) || pass->kept != count)
    {
        csu_log("row index has not the saves");
        return NULL;
    }
    const size_t saves_bytes = sizeof(save_batch) + count * sizeof(batch_save);
    save_batch *batch = (save_batch *)vsh_new((unsigned int)(saves_bytes + pass->text_bytes));
    if (batch == NULL)
    {
        return NULL;
    }
    char *bytes = (char *)batch;
    _sys_memset(bytes, 0, saves_bytes);
    batch->count = count;
    pass->batch = batch;
    pass->text = bytes + saves_bytes;
    pass->text_end = pass->text + pass->text_bytes;
    pass->kept = 0;
    if (count > 0 && (!file_lines_read(rows, on_record, pass) || pass->kept != count))
    {
        csu_log("row index changed");
        vsh_delete(batch);
        return NULL;
    }
    return batch;
}

save_batch *save_batch_of_save(const char *name)
{
    index_pass pass = {.name = name};
    return read_saves(&pass, 0, 0);
}

save_batch *save_batch_of_game(const char *game_id)
{
    index_pass pass = {.game_id = game_id};
    return read_saves(&pass, 0, 0);
}

save_batch *save_batch_of_cloud(void)
{
    index_pass pass = {.all = 1};
    return read_saves(&pass, 0, 1);
}

size_t save_batch_view_id(char sort, const char *game_id, char *view_id, size_t room)
{
    const char letter[2] = {sort, '\0'};
    size_t length = csu_text_append(view_id, 0, room, CSU_SELECT_VIEW_STEM);
    length = csu_text_append(view_id, length, room, letter);
    size_t whole = _sys_strlen(CSU_SELECT_VIEW_STEM) + 1;
    if (game_id != NULL)
    {
        const size_t id_length = _sys_strlen(game_id);
        if (!save_folder_name_valid(game_id, id_length))
        {
            return 0;
        }
        length = csu_text_append(view_id, length, room, CSU_SELECT_GAME_SEPARATOR);
        length = csu_text_append(view_id, length, room, game_id);
        whole += _sys_strlen(CSU_SELECT_GAME_SEPARATOR) + id_length;
    }
    return length == whole ? length : 0;
}

size_t save_batch_view_file(const char *view_id, char *path, size_t room)
{
    const size_t stem = sizeof CSU_SELECT_VIEW_STEM - 1;
    if (_sys_strncmp(view_id, CSU_SELECT_VIEW_STEM, _sys_strlen(CSU_SELECT_VIEW_STEM)) != 0 ||
        !xmb_view_is_sort(view_id[stem]))
    {
        return 0;
    }
    const char letter[] = {xmb_view_file_letter(view_id[stem]), '\0'};
    char name[sizeof CSU_SELECT_LIST_STEM + 1 + sizeof CSU_LIST_SUFFIX];
    size_t length = csu_text_append(name, 0, sizeof name, CSU_SELECT_LIST_STEM);
    length = csu_text_append(name, length, sizeof name, letter);
    csu_text_append(name, length, sizeof name, CSU_LIST_SUFFIX);
    return list_path(name, path, room);
}

save_batch *save_batch_of_view(const char *view_id)
{
    view_names view;
    if (!read_view_names(view_id, &view))
    {
        csu_log("no saves in the selection view");
        return NULL;
    }
    index_pass pass = {.view = &view};
    save_batch *batch = read_saves(&pass, view.count, 0);
    vsh_delete(view.names);
    return batch;
}

void save_batch_free(save_batch *batch)
{
    vsh_delete(batch);
}

void save_batch_select_all(save_batch *batch, int selected)
{
    for (uint32_t i = 0; i < batch->count; ++i)
    {
        const batch_save *save = &batch->saves[i];
        const int takeable = batch->query_known ? save->queried : !save->unseen;
        batch->saves[i].selected = selected != 0 && !save->locked && takeable;
    }
}

void save_batch_place_query(const save_batch *batch, queried_save *saves, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
    {
        saves[i].at = save_batch_index(batch, saves[i].name);
    }
}

void save_batch_note_query(save_batch *batch, const queried_save *saves, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
    {
        const uint32_t at = saves[i].at;
        if (at < batch->count)
        {
            batch->saves[at].queried = 1;
            batch->saves[at].unseen = 0;
            if (saves[i].sized)
            {
                batch->saves[at].kilobytes = saves[i].kilobytes;
            }
        }
    }
    batch->query_known = 1;
}

uint32_t save_batch_selected(const save_batch *batch, uint32_t *kilobytes)
{
    uint32_t count = 0;
    *kilobytes = 0;
    for (uint32_t i = 0; i < batch->count; ++i)
    {
        if (batch->saves[i].selected)
        {
            ++count;
            *kilobytes += batch->saves[i].kilobytes;
        }
    }
    return count;
}

uint32_t save_batch_index(const save_batch *batch, const char *name)
{
    uint32_t i = 0;
    while (i < batch->count && (name == NULL || _sys_strcmp(batch->saves[i].name, name) != 0))
    {
        ++i;
    }
    return i;
}

const batch_save *save_batch_first_selected(const save_batch *batch)
{
    for (uint32_t i = 0; i < batch->count; ++i)
    {
        if (batch->saves[i].selected)
        {
            return &batch->saves[i];
        }
    }
    return NULL;
}

/** What a search of the row index for one save's texts looks for. */
typedef struct
{
    const char *name;
    save_texts_handler handler;
    void *data;
    int found;
} texts_search;

/** Takes a record of the row index: hands the save's texts over when it is the one looked for. */
static int on_texts_record(char *line, size_t length, void *data)
{
    (void)length;
    texts_search *search = (texts_search *)data;
    const char *fields[ROW_INDEX_RECORD_FIELDS_MAX];
    if (line == NULL || !save_record(line, fields) ||
        _sys_strcmp(fields[ROW_INDEX_RECORD_FIELD_SAVE_NAME], search->name) != 0)
    {
        return 1;
    }
    search->found = 1;
    search->handler(fields[ROW_INDEX_RECORD_FIELD_SUBTITLE], fields[ROW_INDEX_RECORD_FIELD_DETAIL],
                    search->data);
    return 0;
}

int save_batch_read_texts(const char *name, save_texts_handler handler, void *data)
{
    texts_search search = {name, handler, data, 0};
    char rows[USER_LISTS_ROWS_PATH_BYTES];
    if (list_path(CSU_ROWS_FILE_NAME, rows, sizeof rows) > 0)
    {
        file_lines_read(rows, on_texts_record, &search);
    }
    return search.found;
}
