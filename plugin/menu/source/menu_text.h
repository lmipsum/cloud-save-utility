// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The save menu's texts. Where explore_plugin has the words the XMB shows for its own saved data,
 * they are borrowed, in the system's language; the save menu's RCO (csu_menu.json) has an English
 * copy under the same label for a system without them, and the texts the system has none like.
 * The texts are read from paf's views, so the functions run in paf's job.
 */

#ifndef CSU_MENU_TEXT_H
#define CSU_MENU_TEXT_H

#include <stddef.h>

/** A text of the save menu by its label. */
typedef struct
{
    const char *label;
    /** Non-zero when explore_plugin has the label, whose text comes first. */
    int borrowed;
} menu_label;

/** A text by its label: explore_plugin's when borrowed, else the save menu's own; NULL without. */
const unsigned short *menu_text(const menu_label *label);

/**
 * A text with its "%1" replaced by a number, as explore_plugin words its counts of saves and the
 * system its USB devices.
 * @param label the text's label
 * @param number decimal digits
 * @param units receives it, NUL-ended; empty when the text is missing
 * @param room the units' room
 */
void menu_text_with_number(const menu_label *label, const char *number, unsigned short *units,
                           size_t room);

/**
 * A text with its "%1" replaced by another, as the system names where a save goes.
 * @param label the text's label
 * @param value UTF-16, NUL-ended; NULL for none
 * @param units receives it, NUL-ended; empty when the text is missing
 * @param room the units' room
 */
void menu_text_with_value(const menu_label *label, const unsigned short *value,
                          unsigned short *units, size_t room);

#endif
