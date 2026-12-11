// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What a copy does with a save the destination has under the same name already, as the Saved Data
 * Utility decides it per destination.
 */

#ifndef CSU_COPY_CONFLICT_H
#define CSU_COPY_CONFLICT_H

#include "destination.h"
#include "save_batch.h"

/**
 * Whether a save of a batch conflicts at the destination: the destination has one under the same
 * name. The system refuses it at another user, whoever has the save. The cloud takes a save of the
 * user's over its own once the user chose so on the conflict page (conflict_page.h).
 * TODO(#127): the system's rule for a USB device and for the logged-in user is not traced yet, so
 * both refuse a same-name save; trace it and take the system's rule.
 */
int copy_conflict_exists(const destination *where, const batch_save *save);

/**
 * The first selected save of a batch, from an index on, that conflicts at the destination.
 * @return its index; the batch's count when there is none
 */
uint32_t copy_conflict_next(const destination *where, const save_batch *saves, uint32_t from);

/** How many of a batch's selected saves conflict at the destination. */
uint32_t copy_conflict_count(const destination *where, const save_batch *saves);

/** Whether a save is the last selected one of a batch: the copy has no save after it. */
int copy_conflict_is_last(const save_batch *saves, uint32_t at);

/**
 * Answers a conflict page: a save to overwrite stays selected, marked so, and the copy replaces the
 * destination's save of its name; one not to stays behind. Apply to All answers alike every
 * conflict after it.
 * @param where the copy's destination
 * @param saves the copy's batch, whose answered saves change
 * @param at the save the page shows
 * @param overwrite nonzero to overwrite the destination's save, 0 to leave the save out
 * @param apply_to_all nonzero to answer every later conflict alike
 * @return the next save to ask of; the batch's count when there is none
 */
uint32_t copy_conflict_answer(const destination *where, save_batch *saves, uint32_t at,
                              int overwrite, int apply_to_all);

#endif
