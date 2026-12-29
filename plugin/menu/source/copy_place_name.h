// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The names of a copy's source and destination, as the Saved Data Utility shows them on its
 * conflict page and its overwrite question: this PS3's users as "PS3" (msg_ps3), a USB device as
 * "USB Device (%1)" by its title, or by its number without one (msg_usb_id), and the cloud by its
 * own name (copy_place_name_rule.h). Everything here reads the save menu's texts and runs in paf's
 * job.
 */

#ifndef CSU_COPY_PLACE_NAME_H
#define CSU_COPY_PLACE_NAME_H

#include <stddef.h>

#include "batch_flow.h"
#include "destination.h"

/** Room for the label of a place's name, UTF-16 units, its "%1" taken out. */
#define COPY_PLACE_LABEL_UNITS 64
/**
 * Room for a place's name, UTF-16 units: a USB device's label holds its title, of
 * BATCH_DEVICE_BYTES, which take as many units at most.
 */
#define COPY_PLACE_NAME_UNITS (COPY_PLACE_LABEL_UNITS + BATCH_DEVICE_BYTES)

/**
 * A place's name.
 * @param where the place
 * @param device a USB device's title, as the system's rows give it; "" when not known
 * @param units receives it, NUL-ended; empty when the text is missing
 * @param room the units' room
 */
void copy_place_name(const destination *where, const char *device, unsigned short *units,
                     size_t room);

#endif
