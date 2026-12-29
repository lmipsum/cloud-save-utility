// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The decisions of a batch delete's notices (batch_menu.c): which saves of the batch are kept in
 * the cloud, the order their notices come in, and what follows the last. Whether the user has a
 * save is read through a function passed in (kept_saves.c reads the disk), so that they run
 * anywhere.
 */

#ifndef CSU_KEPT_SAVES_RULE_H
#define CSU_KEPT_SAVES_RULE_H

#include <stdint.h>

#include "save_batch.h"

/**
 * Whether the user has a save of a name.
 * @param name the save folder's name
 * @param context the reader's own
 * @return 1 when the user has it, else 0
 */
typedef int (*kept_saves_reader)(const char *name, const void *context);

/** What follows a delete's last notice. */
enum kept_saves_after
{
    /** The question of the saves left. */
    KEPT_SAVES_ASK,
    /** The selection again, as after O on the question: no save is left, and there is one. */
    KEPT_SAVES_SELECTION,
    /** The end: no save is left, and no selection to go back to. */
    KEPT_SAVES_END,
};

/**
 * Leaves the selected saves the user has out of a delete: kept, and no longer selected; each is
 * looked for once. Any save marked kept before is not kept any more unless found again.
 * @param saves the delete's batch
 * @param has whether the user has a save
 * @param context handed to has
 * @return how many saves are kept
 */
uint32_t kept_saves_leave_out(save_batch *saves, kept_saves_reader has, const void *context);

/**
 * The next save a batch keeps (batch_save's kept), in the batch's order.
 * @param saves the delete's batch, left out already
 * @param from the batch's place it is looked for from
 * @return its place; the batch's count when none from there on is kept
 */
uint32_t kept_saves_next(const save_batch *saves, uint32_t from);

/**
 * What follows a delete's last notice.
 * @param saves the delete's batch, left out already
 * @param has_selection whether the saves were chosen on a selection page
 */
enum kept_saves_after kept_saves_after(const save_batch *saves, int has_selection);

#endif
