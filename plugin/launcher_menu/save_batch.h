// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The saves in the cloud one of the save menu's actions is for: the row's save, every save of the
 * row's game, or the saves the user ticks on the selection page; never one of a name no save
 * folder can have (save_folder_name.h). Their texts are the app's row index's (row_index_record.h),
 * copied for only the batch's saves and only those its pages show for every save; a save's
 * sub-title and detail, up to 1 KB, are read when its row is focused (save_batch_read_texts). The
 * lists are read from the folder of the menu's target (menu_target.h), the one the row was on. A
 * batch lives on the VSH's heap, as the modules write no globals, in one block with its saves and
 * their texts. The logged-in user's own saves, for a copy to the cloud, are a batch too
 * (local_saves.h).
 */

#ifndef CSU_SAVE_BATCH_H
#define CSU_SAVE_BATCH_H

#include <stddef.h>
#include <stdint.h>

#include "csu_plugin_paths.h"
#include "save_folder_name.h"

/** A save of a batch; its texts are in the batch's block. */
typedef struct
{
    /** The save folder's name. */
    const char *name;
    const char *title;
    /** When the save was stored, and its size, as the XMB shows them. */
    const char *updated;
    const char *size;
    /**
     * The icon its XMB row shows, as the row index has it (row_index_record.h), for the pages'
     * thumbnail (save_thumbnail.h); empty when not known, and for a save of the console's own
     * (local_saves.h), which has no row.
     */
    const char *icon;
    /** The size in KB, which the selection page sums. */
    uint32_t kilobytes;
    /** Whether the action is for this save. */
    uint8_t selected;
    /** Whether the save cannot be copied (local_saves.h), so that it is never selected. */
    uint8_t locked;
    /**
     * Whether neither the selection list showed the save yet (select_made_rows.h) nor the system's
     * database listed it (save_query.h), so that it is not selected either: the list may leave out
     * a save of the folder.
     */
    uint8_t unseen;
    /** Whether the user chose on its conflict page to replace the destination's save. */
    uint8_t overwrite;
    /** Whether the system's database has the save among those a copy may take (save_query.h). */
    uint8_t queried;
    /**
     * Whether a delete leaves the save in the cloud, as the logged-in user has it
     * (kept_saves_rule.h); it is not selected then.
     */
    uint8_t kept;
} batch_save;

/** A batch: the saves in the order their list shows them, then their texts. */
typedef struct
{
    /** How many saves follow. */
    uint32_t count;
    /** The rows its selection list has, which it is counted out of; 0 for its own count. */
    uint32_t listed;
    /** Whether the system's database told which saves a copy may take (save_batch_note_query). */
    uint32_t query_known;
    batch_save saves[];
} save_batch;

/**
 * A save the system's database lists for a copy: its folder's name, its size in KB when the
 * database has one, and its place in the batch (save_batch_place_query).
 */
typedef struct
{
    char name[SAVE_FOLDER_NAME_MAX + 1];
    uint32_t kilobytes;
    /** Whether the database had a size, so that kilobytes counts. */
    uint8_t sized;
    /** The save's place in the batch; the batch's count when it has none of the name. */
    uint32_t at;
} queried_save;

/**
 * The one save of a name, selected, read from the row index.
 * @return on the VSH's heap (save_batch_free); NULL when the row index has none of it
 */
save_batch *save_batch_of_save(const char *name);

/**
 * Every save of a game, selected, read from the row index.
 * @return on the VSH's heap (save_batch_free); NULL when the row index has none
 */
save_batch *save_batch_of_game(const char *game_id);

/**
 * Every save in the cloud, as the row index lists them, read once for a flow that asks of many
 * whether the cloud has a save of their names (destination.h).
 * @return on the VSH's heap (save_batch_free); a batch without saves when the row index has none;
 *         NULL when it could not be read whole, so that no copy goes on without knowing what the
 *         cloud has
 */
save_batch *save_batch_of_cloud(void);

/**
 * The longest view of the saves to choose from, with its NUL: the stem, the sort's letter, and for
 * a game's the separator and the game's ID, which a save folder's name starts with.
 */
#define SAVE_BATCH_VIEW_BYTES                                                                      \
    (sizeof CSU_SELECT_VIEW_STEM - 1 + 1 + sizeof CSU_SELECT_GAME_SEPARATOR - 1 +                  \
     SAVE_FOLDER_NAME_MAX + 1)
/**
 * A view's file, with its NUL (save_batch_view_file): the list folder, the stem, the sort's letter
 * and the suffix.
 */
#define SAVE_BATCH_VIEW_FILE_BYTES                                                                 \
    (CSU_LIST_FOLDER_LENGTH + sizeof CSU_SELECT_LIST_STEM - 1 + 1 + sizeof CSU_LIST_SUFFIX - 1 + 1)

/**
 * The view of the saves to choose from in a sort, as the app's XmbSelectView names it: of all
 * saves, or of a game's.
 * @param sort the sort's letter (xmb_view.h)
 * @param game_id the game's ID; NULL for all saves
 * @param view_id receives the view, NUL-ended; SAVE_BATCH_VIEW_BYTES
 * @param room view_id's bytes
 * @return the view's length; 0 when the ID is no start of a save folder's name, or the view does
 *         not fit
 */
size_t save_batch_view_id(char sort, const char *game_id, char *view_id, size_t room);

/**
 * The file of a view of the saves to choose from, in the list folder the menu reads (the target's,
 * or without one the logged-in user's): the file of the view's sort, which holds every view of it
 * (the app's XmbSelectFile).
 * @param view_id the view (save_batch_view_id())
 * @param path receives the file's path, NUL-ended; SAVE_BATCH_VIEW_FILE_BYTES
 * @param room path's bytes
 * @return the path's length; 0 when the view is none of these, no folder is known, or it does not
 *         fit
 */
size_t save_batch_view_file(const char *view_id, char *path, size_t room);

/**
 * The saves a view of the saves to choose from lists, in its order, none selected.
 * @param view_id the view (save_batch_view_id())
 * @return on the VSH's heap (save_batch_free); NULL when there is no such view, it is empty, or the
 * row index does not have every save of it
 */
save_batch *save_batch_of_view(const char *view_id);

/** Takes a save's own sub-title and detail, as its PARAM.SFO has them, unescaped. */
typedef void (*save_texts_handler)(const char *subtitle, const char *detail, void *data);

/**
 * Reads a save's sub-title and detail from the row index and hands them over; the texts last only
 * as long as the call.
 * @param name the save folder's name
 * @param handler takes the texts, once
 * @param data passed to the handler
 * @return 1 when the index has the save, else 0
 */
int save_batch_read_texts(const char *name, save_texts_handler handler, void *data);

/**
 * Finds the places of the saves the system's database lists for a copy among the batch's saves,
 * by their names. A name the batch has not gets the batch's count.
 */
void save_batch_place_query(const save_batch *batch, queried_save *saves, uint32_t count);

/**
 * Notes the saves the system's database lists for a copy, once placed: each of the batch's saves
 * among them may be selected at once, with the size the database has of it, when it has one; one
 * the batch has not is left out, so that nothing but the user's own save folders is ever taken.
 */
void save_batch_note_query(save_batch *batch, const queried_save *saves, uint32_t count);

/** Frees a batch with its texts. */
void save_batch_free(save_batch *batch);

/**
 * Selects the saves of a batch a copy may take, or none: once the system's database told them
 * (save_batch_note_query), those it lists, as the Saved Data Utility's Select All takes them; until
 * then, those the selection list has shown. A locked save is never selected.
 */
void save_batch_select_all(save_batch *batch, int selected);

/**
 * How many of a batch's saves are selected.
 * @param batch the batch
 * @param kilobytes set to their sizes' sum
 */
uint32_t save_batch_selected(const save_batch *batch, uint32_t *kilobytes);

/** The first selected save in the batch's order; NULL when none is. */
const batch_save *save_batch_first_selected(const save_batch *batch);

/** Where a save of a name is in the batch's order; the batch's count when it has none of it. */
uint32_t save_batch_index(const save_batch *batch, const char *name);

#endif
