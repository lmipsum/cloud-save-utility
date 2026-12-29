// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The batch of a savedata folder is made in paf's job as the user asks for the selection page, so
 * only the folder's own entries are read, in one pass; a single save's folder is read with its
 * files' sizes at once (cellFsGetDirectoryEntries). Each save keeps only the bytes of its texts.
 */
#include "local_saves.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "console_names.h"
#include "csu_file.h"
#include "csu_text.h"
#include "save_folder_name.h"
#include "sfo.h"
#include "sys_prx_for_user.h"
#include "vsh_types.h"

#define PATH_BYTES 128
#define KILOBYTE 1024u
/** A PARAM.SFO is a few kilobytes; one far larger is not read. */
#define SFO_MAX_BYTES (64u * 1024u)
#define TITLE_BYTES (SFO_TITLE_MAX + 1)
/** The entries a folder is read by at a time, the savedata folder's and a save folder's. */
#define ENTRIES_AT_ONCE 16
/**
 * @name First room
 * The room the saves and their texts are first read into, which doubles as it fills.
 * @{
 */
#define FIRST_SAVES 64
#define FIRST_TEXT_BYTES 4096
/** @} */

uint32_t local_saves_file_kilobytes(uint64_t bytes)
{
    return (uint32_t)((bytes + KILOBYTE - 1) / KILOBYTE);
}

/** A path of a folder and a name in it; 0 when it does not fit. */
static size_t join(char *path, const char *folder, const char *name)
{
    size_t length = csu_text_append(path, 0, PATH_BYTES, folder);
    length = csu_text_append(path, length, PATH_BYTES, "/");
    length = csu_text_append(path, length, PATH_BYTES, name);
    return length == _sys_strlen(folder) + 1 + _sys_strlen(name) ? length : 0;
}

/**
 * Reads a save folder's PARAM.SFO of a size: whether the save cannot be copied, as it is broken or
 * its game forbids it, and the game's title.
 * @param sfo_path the PARAM.SFO's path
 * @param size the PARAM.SFO's size in bytes, as its folder lists it
 * @param title receives the title, TITLE_BYTES; empty when it cannot be read
 * @return 1 when the save cannot be copied, or the file is too large or cannot be read
 */
static int read_sfo(const char *sfo_path, uint64_t size, char *title)
{
    title[0] = '\0';
    if (size > SFO_MAX_BYTES)
    {
        return 1;
    }
    uint8_t *sfo = (uint8_t *)vsh_new((unsigned int)size + 1);
    if (sfo == NULL)
    {
        return 1;
    }
    const int64_t read = csu_read_file(sfo_path, (char *)sfo, size + 1);
    const size_t bytes = read > 0 ? (size_t)read : 0;
    const int locked = !sfo_is_param_sfo(sfo, bytes) || sfo_locked(sfo, bytes);
    sfo_title(sfo, bytes, title, TITLE_BYTES);
    vsh_delete(sfo);
    return locked;
}

/** What a save folder holds: its size, each file in whole kilobytes, and its PARAM.SFO's. */
typedef struct
{
    uint32_t kilobytes;
    int has_sfo;
    uint64_t sfo_bytes;
} folder_files;

/** Reads a save folder's files with their sizes; 0 when it cannot be opened. */
static int read_folder(const char *folder, CellFsDirectoryEntry *entries, folder_files *files)
{
    int directory = -1;
    if (cellFsOpendir(folder, &directory) != 0)
    {
        return 0;
    }
    *files = (folder_files){0, 0, 0};
    uint32_t count = 0;
    while (cellFsGetDirectoryEntries(directory, entries, ENTRIES_AT_ONCE * sizeof *entries,
                                     &count) == 0 &&
           count > 0)
    {
        for (uint32_t i = 0; i < count; ++i)
        {
            if (entries[i].entry_name.d_type != CELL_FS_TYPE_REGULAR)
            {
                continue;
            }
            files->kilobytes += local_saves_file_kilobytes(entries[i].attribute.st_size);
            if (_sys_strcmp(entries[i].entry_name.d_name, CONSOLE_PARAM_SFO_FILE) == 0)
            {
                files->has_sfo = 1;
                files->sfo_bytes = entries[i].attribute.st_size;
            }
        }
    }
    cellFsClosedir(directory);
    return 1;
}

/** A save as it is read: where its texts are among the texts read, its size and its lock. */
typedef struct
{
    uint32_t name_at;
    uint32_t title_at;
    uint32_t date_at;
    uint32_t kilobytes;
    uint8_t locked;
} read_save;

/** The saves read so far, and their texts, in blocks that grow as they fill. */
typedef struct
{
    read_save *saves;
    size_t save_room;
    uint32_t count;
    char *texts;
    size_t text_bytes;
    size_t text_room;
} saves_read;

/**
 * Makes a block hold at least a size, keeping the bytes it holds.
 * @return 0 without room on the heap, and the block is as it was
 */
static int grow(void **block, size_t used, size_t *room, size_t needed)
{
    if (needed <= *room)
    {
        return 1;
    }
    const size_t bigger = *room * 2 > needed ? *room * 2 : needed;
    char *grown = (char *)vsh_new((unsigned int)bigger);
    if (grown == NULL)
    {
        return 0;
    }
    for (size_t i = 0; i < used; ++i)
    {
        grown[i] = ((const char *)*block)[i];
    }
    if (*block != NULL)
    {
        vsh_delete(*block);
    }
    *block = grown;
    *room = bigger;
    return 1;
}

/**
 * Keeps a text with its NUL in a room of a size, cut to it.
 * @return its place among the texts; -1 without room on the heap
 */
static int64_t keep_text(saves_read *read, const char *text, size_t room)
{
    const size_t at = read->text_bytes;
    if (!grow((void **)&read->texts, at, &read->text_room, at + room))
    {
        return -1;
    }
    csu_text_append(read->texts + at, 0, room, text);
    read->text_bytes += room;
    return (int64_t)at;
}

/**
 * Keeps a save of the batch: its name, its game's title, room for its date, its size and its lock.
 * @return 0 without room on the heap
 */
static int keep_save(saves_read *read, const char *name, const char *title, uint32_t kilobytes,
                     int locked)
{
    if (!grow((void **)&read->saves, read->count * sizeof(read_save), &read->save_room,
              (read->count + 1) * sizeof(read_save)))
    {
        return 0;
    }
    const int64_t name_at = keep_text(read, name, _sys_strlen(name) + 1);
    const int64_t title_at = keep_text(read, title, _sys_strlen(title) + 1);
    // Empty until the save's row tells it (local_saves_set_date).
    const int64_t date_at = keep_text(read, "", LOCAL_SAVES_DATE_BYTES);
    if (name_at < 0 || title_at < 0 || date_at < 0)
    {
        return 0;
    }
    read->saves[read->count++] = (read_save){(uint32_t)name_at, (uint32_t)title_at,
                                             (uint32_t)date_at, kilobytes, (uint8_t)locked};
    return 1;
}

/**
 * Whether a folder's name is one of the user's saves: one a save folder can have, but not the
 * app's own save, the user's sign-in and lists, which is never copied.
 */
static int user_save_name(const char *name)
{
    const size_t length = _sys_strlen(name);
    return save_folder_name_valid(name, length) && !save_folder_is_app_save(name, length);
}

/**
 * Reads a save folder of the savedata folder as a save of the batch, with its size, its title and
 * its lock from its files.
 * @return 0 without room on the heap
 */
static int read_one(saves_read *read, const char *savedata, const char *name,
                    CellFsDirectoryEntry *entries)
{
    char folder[PATH_BYTES];
    char sfo[PATH_BYTES];
    folder_files files;
    if (!user_save_name(name) || join(folder, savedata, name) == 0 ||
        join(sfo, folder, CONSOLE_PARAM_SFO_FILE) == 0 || !read_folder(folder, entries, &files))
    {
        return 1;
    }
    char title[TITLE_BYTES] = "";
    // A save without a PARAM.SFO is broken.
    const int locked = !files.has_sfo || read_sfo(sfo, files.sfo_bytes, title);
    return keep_save(read, name, title, files.kilobytes, locked);
}

/**
 * Keeps a folder of the savedata folder as a save of the batch by its name alone, whether or not
 * the system's list shows it (select_made_rows.h): its size, its date and whether it can be copied
 * come from its row or the system's database (local_saves.h).
 * @return 0 without room on the heap
 */
static int read_name(saves_read *read, const char *name)
{
    if (!user_save_name(name))
    {
        return 1;
    }
    return keep_save(read, name, "", 0, 0);
}

/**
 * Reads the savedata folder's saves by their folders' names: one pass over the folder alone, as
 * the user waits for the selection page.
 * @param read receives the saves
 * @param savedata the savedata folder's path
 * @param entries room for the savedata folder's entries
 * @return 0 when it cannot be read whole
 */
static int read_all(saves_read *read, const char *savedata, CellFsDirectoryEntry *entries)
{
    int directory = -1;
    if (cellFsOpendir(savedata, &directory) != 0)
    {
        return 0;
    }
    int whole = 1;
    uint32_t count = 0;
    while (whole &&
           cellFsGetDirectoryEntries(directory, entries, ENTRIES_AT_ONCE * sizeof *entries,
                                     &count) == 0 &&
           count > 0)
    {
        for (uint32_t i = 0; whole && i < count; ++i)
        {
            if (entries[i].entry_name.d_type == CELL_FS_TYPE_DIRECTORY)
            {
                whole = read_name(read, entries[i].entry_name.d_name);
            }
        }
    }
    cellFsClosedir(directory);
    return whole;
}

/** The batch of the saves read, in one block with their texts; NULL without room on the heap. */
static save_batch *batch_of(const saves_read *read)
{
    const size_t saves_bytes = sizeof(save_batch) + read->count * sizeof(batch_save);
    save_batch *batch = (save_batch *)vsh_new((unsigned int)(saves_bytes + read->text_bytes));
    if (batch == NULL)
    {
        return NULL;
    }
    char *bytes = (char *)batch;
    _sys_memset(bytes, 0, saves_bytes);
    char *texts = bytes + saves_bytes;
    _sys_memcpy(texts, read->texts, read->text_bytes);
    batch->count = read->count;
    for (uint32_t i = 0; i < read->count; ++i)
    {
        const read_save *from = &read->saves[i];
        batch_save *save = &batch->saves[i];
        save->name = texts + from->name_at;
        save->title = texts + from->title_at;
        save->updated = texts + from->date_at;
        save->size = "";
        save->icon = "";
        save->kilobytes = from->kilobytes;
        save->locked = from->locked;
        // Until the selection list shows it (save_batch.h).
        save->unseen = 1;
    }
    return batch;
}

/** Reads saves of a savedata folder for a batch: all of them, or one of a name. */
typedef int (*saves_reader)(saves_read *read, const char *savedata, const char *name,
                            CellFsDirectoryEntry *entries);

/** Reads every save of the savedata folder (read_all), whatever the name. */
static int read_every(saves_read *read, const char *savedata, const char *name,
                      CellFsDirectoryEntry *entries)
{
    (void)name;
    return read_all(read, savedata, entries);
}

/** The batch of the saves a reader reads; NULL when none were read whole. */
static save_batch *batch_read(const char *savedata, const char *name, saves_reader reader)
{
    CellFsDirectoryEntry *entries =
        (CellFsDirectoryEntry *)vsh_new(ENTRIES_AT_ONCE * sizeof(CellFsDirectoryEntry));
    saves_read read = {NULL, 0, 0, NULL, 0, 0};
    const int whole =
        entries != NULL &&
        grow((void **)&read.saves, 0, &read.save_room, FIRST_SAVES * sizeof(read_save)) &&
        grow((void **)&read.texts, 0, &read.text_room, FIRST_TEXT_BYTES) &&
        reader(&read, savedata, name, entries);
    save_batch *batch = whole && read.count > 0 ? batch_of(&read) : NULL;
    void *blocks[] = {entries, read.saves, read.texts};
    for (size_t i = 0; i < sizeof blocks / sizeof blocks[0]; ++i)
    {
        if (blocks[i] != NULL)
        {
            vsh_delete(blocks[i]);
        }
    }
    return batch;
}

save_batch *local_saves_of(const char *savedata)
{
    return batch_read(savedata, NULL, read_every);
}

save_batch *local_saves_of_save(const char *savedata, const char *name)
{
    save_batch *batch = batch_read(savedata, name, read_one);
    if (batch != NULL)
    {
        batch->saves[0].selected = !batch->saves[0].locked;
        batch->saves[0].unseen = 0;
    }
    return batch;
}

size_t local_saves_title_of(const char *savedata, const char *name, char *title, size_t room)
{
    char folder[PATH_BYTES];
    char sfo[PATH_BYTES];
    CellFsStat stat;
    char read[TITLE_BYTES] = "";
    if (room == 0)
    {
        return 0;
    }
    title[0] = '\0';
    if (!save_folder_name_valid(name, _sys_strlen(name)) || join(folder, savedata, name) == 0 ||
        join(sfo, folder, CONSOLE_PARAM_SFO_FILE) == 0 || cellFsStat(sfo, &stat) != 0)
    {
        return 0;
    }
    read_sfo(sfo, stat.st_size, read);
    return csu_text_append(title, 0, room, read);
}

void local_saves_set_date(save_batch *batch, uint32_t save, const char *date)
{
    if (save < batch->count)
    {
        // The batch's own room for it (keep_save), which only this writes.
        csu_text_append((char *)batch->saves[save].updated, 0, LOCAL_SAVES_DATE_BYTES, date);
    }
}
