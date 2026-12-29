// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The system's check box on a widget, as the Saved Data Utility puts one on each row of its
 * selection list and on its "Apply to All" button (ps3_savedata_plugin, 4.82/4.88, ELF addresses
 * below). The boxes are paf widgets: everything here runs in paf's job.
 */

#ifndef CSU_CHECK_BOX_H
#define CSU_CHECK_BOX_H

/**
 * Gives a list row's widget its box, shown and in the state given, without an animation: the list
 * makes its rows' widgets anew as it scrolls, so a row may have lost the box it had.
 * @param item the row's widget (its PhXmItem)
 * @param checked nonzero for a checked box
 */
void check_box_ensure(void *item, int checked);

/**
 * Sets a widget's box with the system's animation; the widget gets a box when it has none.
 * @param item the row's widget or the button
 * @param checked nonzero for a checked box
 */
void check_box_set(void *item, int checked);

/**
 * Gives a list row's widget the box of a save that cannot be copied, as ps3_savedata_plugin's
 * Copy Multiple does (its 0x136f0); a row that has one keeps it.
 * @param item the row's widget (its PhXmItem)
 */
void check_box_add_cannot_check(void *item);

/**
 * Takes a list row's box away, either kind, as ps3_savedata_plugin does as the list lets the row
 * go (its 0x20600); a row without one stays so.
 * @param item the row's widget (its PhXmItem)
 */
void check_box_remove(void *item);

/** Gives a button a box, unchecked, placed as the Saved Data Utility's "Apply to All" has it. */
void check_box_add_to_button(void *button);

#endif
