// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * ps3_savedata_plugin (4.82/4.88) gives a copy to another user conflict type 1, the refusal (ELF
 * 0x12394), whether or not the save is that user's or copy-protected, as it does when run. A copy
 * to the logged-in user or to a USB device asks whether to overwrite (4.88), as a copy to Online
 * Storage does.
 */
#include "copy_conflict_rule.h"

#include <stddef.h>

int copy_conflict_rule_overwrites(const destination *where, const destination *logged_in)
{
    switch (where->kind)
    {
    case DESTINATION_CLOUD:
    case DESTINATION_USB:
        return 1;
    case DESTINATION_USER:
        return logged_in != NULL && logged_in->kind == DESTINATION_USER &&
               where->number == logged_in->number;
    default:
        return 0;
    }
}
