// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_ended_rule.h"

#include <stddef.h>

#include "csu_text.h"
#include "sys_prx_for_user.h"

void batch_ended_listing_clear(batch_ended_listing *listing)
{
    listing->seen.count = 0;
    listing->seen.left_out = 0;
    listing->ended.count = 0;
    listing->ended.left_out = 0;
}

/** Adds a name to a stem's list, or marks it left out when the list is full. */
static void add(batch_ended_names *names, const char *name)
{
    if (names->count == BATCH_ENDED_LISTED_MAX)
    {
        names->left_out = 1;
        return;
    }
    csu_text_append(names->names[names->count++], 0, BATCH_ENDED_NAME_BYTES, name);
}

int batch_ended_listing_note(batch_ended_listing *listing, const char *name)
{
    // A name whose path would not fit was never a round's: its file stays as it is.
    if (_sys_strlen(name) >= BATCH_ENDED_NAME_BYTES)
    {
        return 0;
    }
    if (_sys_strncmp(name, BATCH_ENDED_SEEN_STEM, _sys_strlen(BATCH_ENDED_SEEN_STEM)) == 0)
    {
        add(&listing->seen, name);
        return 1;
    }
    if (_sys_strncmp(name, BATCH_ENDED_STEM, _sys_strlen(BATCH_ENDED_STEM)) == 0)
    {
        add(&listing->ended, name);
        return 1;
    }
    return 0;
}
