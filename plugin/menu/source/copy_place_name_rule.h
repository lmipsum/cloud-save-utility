// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * How a copy's source or destination is named (copy_place_name.h), and how much of a USB device's
 * title is kept to name it by.
 */

#ifndef CSU_COPY_PLACE_NAME_RULE_H
#define CSU_COPY_PLACE_NAME_RULE_H

#include <stddef.h>

#include "destination.h"

/** The forms of a place's name. */
enum copy_place_form
{
    /** The cloud's own name. */
    COPY_PLACE_CLOUD,
    /** "USB Device (%1)" with the device's title. */
    COPY_PLACE_USB_TITLE,
    /** "USB Device (%1)" with the device's number, as its title is not known. */
    COPY_PLACE_USB_NUMBER,
    /** "PS3", for this PS3's users. */
    COPY_PLACE_PS3,
};

/**
 * The form of a place's name.
 * @param where the place
 * @param device a USB device's title; "" when not known
 * @return the form
 */
enum copy_place_form copy_place_name_form(const destination *where, const char *device);

/**
 * Keeps as much of a USB device's title as its room takes, whole characters only. How the system
 * cuts a title longer than its row is not traced; such titles are cut at a character's start.
 * @param kept receives the title, NUL-ended; "" when there is none
 * @param room kept's bytes, at least 1
 * @param title the title as the device's row has it; NULL when it has none
 */
void copy_place_name_keep_title(char *kept, size_t room, const char *title);

#endif
