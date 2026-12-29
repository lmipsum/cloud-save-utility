// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The saves in the cloud a delete leaves there: those the logged-in user's saved data on this PS3
 * has, a folder of the save's name with its PARAM.SFO. The app keeps them out of its delete too
 * (XmbPick's DeleteXmbSaves), as the next sync would only upload them again; the save menu shows a
 * notice for each before it asks, and leaves them out of the delete (kept_saves_rule.h).
 */

#ifndef CSU_KEPT_SAVES_H
#define CSU_KEPT_SAVES_H

#include <stdint.h>

#include "destination.h"
#include "save_batch.h"

/**
 * Whether the user has a save of a name: its folder with its PARAM.SFO.
 * @param user the logged-in user
 * @param name the save folder's name
 * @return 1 when the user has it, else 0
 */
int kept_saves_user_has(const destination *user, const char *name);

/**
 * Leaves the selected saves the user has out of a delete (kept_saves_leave_out).
 * @param user the logged-in user
 * @param saves the delete's batch
 * @return how many saves are kept
 */
uint32_t kept_saves_leave_out_user(const destination *user, save_batch *saves);

#endif
