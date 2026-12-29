// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Whether a copy's destination takes a save over the save of its name there, as the Saved Data
 * Utility decides it: the cloud, the logged-in user and a USB device do, after the user's Yes;
 * another user never does (copy_conflict.h).
 */

#ifndef CSU_COPY_CONFLICT_RULE_H
#define CSU_COPY_CONFLICT_RULE_H

#include "destination.h"

/**
 * Whether a destination takes a save over the save of its name there.
 * @param where the copy's destination
 * @param logged_in the logged-in user; NULL when none is known, so that no user's save is taken
 *        over
 * @return 1 when it does; 0 when it refuses the save
 */
int copy_conflict_rule_overwrites(const destination *where, const destination *logged_in);

#endif
