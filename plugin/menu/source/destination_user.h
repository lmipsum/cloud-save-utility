// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The users of this PS3 as destinations of a copy of saves in the cloud, as the rows of the Saved
 * Data Utility's chooser tell them, and the logged-in user as the source of an upload; its USB
 * devices' rows tell theirs (destination.h).
 */

#ifndef CSU_DESTINATION_USER_H
#define CSU_DESTINATION_USER_H

#include <stddef.h>
#include <stdint.h>

#include "destination.h"

/**
 * @name The numbers the system gives its users
 * Their home folders' eight digits name them.
 * @{
 */
#define DESTINATION_USER_FIRST 1
#define DESTINATION_USER_LAST 99999999
/** @} */

/**
 * The logged-in user as a destination.
 * @param where receives the destination
 * @return 1 when a user is logged in; 0 when not, and the destination's number is 0
 */
int destination_current_user(destination *where);

/**
 * The user of a number as a destination, as a row of the system's users gives it (user.id).
 * @param number the user's number
 * @param where receives the destination when the number is in the range above, whether or not
 *     that user has a home folder; left as it was otherwise
 * @return 1 when the user's home folder exists; else 0
 */
int destination_user(int32_t number, destination *where);

#endif
