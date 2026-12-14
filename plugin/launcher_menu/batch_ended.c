// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_ended.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stdint.h>

#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "heap_address_file.h"
#include "sys_prx_for_user.h"

/**
 * A file's path in CSU_TMP_DIR.
 * @return the path's length; 0 when it does not fit
 */
static size_t tmp_path(const char *name, char *path, size_t room)
{
    size_t length = csu_text_append(path, 0, room, CSU_TMP_DIR);
    length = csu_text_append(path, length, room, name);
    return length == _sys_strlen(CSU_TMP_DIR) + _sys_strlen(name) ? length : 0;
}

size_t batch_ended_path(const char *stem, const void *object, char *path, size_t room)
{
    size_t length = tmp_path(stem, path, room);
    const size_t before = length;
    length = length > 0 ? heap_address_file_put_hex(path, length, room, object) : 0;
    return length > before ? length : 0;
}

int batch_ended_hand_over(const void *object)
{
    char writing[BATCH_ENDED_PATH_BYTES];
    char ended[BATCH_ENDED_PATH_BYTES];
    if (batch_ended_path(BATCH_ENDED_WRITING_STEM, object, writing, sizeof writing) == 0 ||
        batch_ended_path(BATCH_ENDED_STEM, object, ended, sizeof ended) == 0)
    {
        return 0;
    }
    if (!heap_address_file_write(writing, object) || cellFsRename(writing, ended) != 0)
    {
        cellFsUnlink(writing);
        csu_log("ended batch not handed over");
        return 0;
    }
    return 1;
}

/** What a pass over the directory does with each file of a stem. */
typedef void (*file_action)(const char *path, const char *name, size_t size,
                            batch_ended_free free_object);

/** Passes each file of a stem in CSU_TMP_DIR to an action, reading the folder itself. */
static void each_file(const char *stem, file_action action, size_t size,
                      batch_ended_free free_object)
{
    int directory;
    if (cellFsOpendir(CSU_TMP_ROOT, &directory) != 0)
    {
        return;
    }
    CellFsDirent entry;
    uint64_t read = 0;
    while (cellFsReaddir(directory, &entry, &read) == 0 && read > 0)
    {
        char path[BATCH_ENDED_PATH_BYTES];
        if (_sys_strncmp(entry.d_name, stem, _sys_strlen(stem)) == 0 &&
            tmp_path(entry.d_name, path, sizeof path) > 0)
        {
            action(path, entry.d_name, size, free_object);
        }
    }
    cellFsClosedir(directory);
}

/** A file an earlier round saw: its object is freed, if it reads back as written, and it goes. */
static void free_seen(const char *path, const char *name, size_t size, batch_ended_free free_object)
{
    (void)name;
    void *object = heap_address_file_read(path, (uint32_t)size);
    // A file still there is found again, by this round's pass over the folder or by the next
    // round, so its object is freed only once the file is gone.
    if (cellFsUnlink(path) != 0)
    {
        csu_log("ended batch file not taken away");
        return;
    }
    if (object != NULL)
    {
        free_object(object);
    }
    else
    {
        csu_log("ended batch file not as written");
    }
}

/** A file that ended since the last round: it is seen now, and freed on the next. */
static void mark_seen(const char *path, const char *name, size_t size, batch_ended_free free_object)
{
    (void)size;
    (void)free_object;
    char seen_name[BATCH_ENDED_PATH_BYTES];
    size_t length = csu_text_append(seen_name, 0, sizeof seen_name, BATCH_ENDED_SEEN_STEM);
    length =
        csu_text_append(seen_name, length, sizeof seen_name, name + _sys_strlen(BATCH_ENDED_STEM));
    char seen[BATCH_ENDED_PATH_BYTES];
    if (tmp_path(seen_name, seen, sizeof seen) == 0 || cellFsRename(path, seen) != 0)
    {
        csu_log("ended batch not marked seen");
    }
}

/** Takes a file away whatever it holds. */
static void take_away(const char *path, const char *name, size_t size, batch_ended_free free_object)
{
    (void)name;
    (void)size;
    (void)free_object;
    cellFsUnlink(path);
}

/** Passes each listed file of a stem to an action, then the folder's other files of the stem. */
static void each_listed(const batch_ended_names *names, const char *stem, file_action action,
                        size_t size, batch_ended_free free_object)
{
    for (uint8_t i = 0; i < names->count; ++i)
    {
        char path[BATCH_ENDED_PATH_BYTES];
        // The listing took only names whose path fits.
        tmp_path(names->names[i], path, sizeof path);
        action(path, names->names[i], size, free_object);
    }
    // The listed ones are gone from the stem by now: the pass finds only those left out.
    if (names->left_out)
    {
        each_file(stem, action, size, free_object);
    }
}

void batch_ended_round_listed(const batch_ended_listing *listing, size_t size,
                              batch_ended_free free_object)
{
    // The seen first: a file renamed seen in this round is never freed in it.
    each_listed(&listing->seen, BATCH_ENDED_SEEN_STEM, free_seen, size, free_object);
    each_listed(&listing->ended, BATCH_ENDED_STEM, mark_seen, size, free_object);
}

void batch_ended_round(size_t size, batch_ended_free free_object)
{
    batch_ended_listing listing;
    batch_ended_listing_clear(&listing);
    int directory;
    if (cellFsOpendir(CSU_TMP_ROOT, &directory) == 0)
    {
        CellFsDirent entry;
        uint64_t read = 0;
        while (cellFsReaddir(directory, &entry, &read) == 0 && read > 0)
        {
            batch_ended_listing_note(&listing, entry.d_name);
        }
        cellFsClosedir(directory);
    }
    batch_ended_round_listed(&listing, size, free_object);
}

void batch_ended_forget(void)
{
    static const char *const kStems[] = {BATCH_ENDED_WRITING_STEM, BATCH_ENDED_STEM,
                                         BATCH_ENDED_SEEN_STEM};
    for (size_t i = 0; i < sizeof kStems / sizeof kStems[0]; ++i)
    {
        each_file(kStems[i], take_away, 0, NULL);
    }
}
