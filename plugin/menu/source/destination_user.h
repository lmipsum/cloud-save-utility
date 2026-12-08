// SPDX-License-Identifier: GPL-3.0-or-later
// The users of this PS3 as destinations of a copy of saves in the cloud, as the rows of the Saved
// Data Utility's chooser tell them, and the logged-in user as the source of an upload; its USB
// devices' rows tell theirs (destination.h).

#ifndef CSU_DESTINATION_USER_H
#define CSU_DESTINATION_USER_H

#include <stddef.h>
#include <stdint.h>

#include "destination.h"

// The numbers the system gives its users, which their home folders' eight digits name.
#define DESTINATION_USER_FIRST 1
#define DESTINATION_USER_LAST 99999999

/**
 * The logged-in user as a destination.
 * @return 0 when no user is logged in, and the destination's number is 0
 */
int destination_current_user(destination *where);

/**
 * The user of a number as a destination, as a row of the system's users gives it (user.id).
 * @param where written whether or not the user is one
 * @return 0 when no user of that number has a home folder
 */
int destination_user(int32_t number, destination *where);

#endif
