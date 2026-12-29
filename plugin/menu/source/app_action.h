// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What the save menu asks the app for, as the action file of the app's XmbPlace holds it, which the
 * app's TakeXmbAction reads as it starts.
 */

#ifndef CSU_APP_ACTION_H
#define CSU_APP_ACTION_H

#include <stddef.h>

#include "destination.h"
#include "save_batch.h"

/**
 * @name The action file's first lines
 * An action, for one save or several, is a first line, then one save folder name per line, with
 * "\n" between the lines and none after the last. The first lines look like this:
 *
 *     copy:user:00000001    copy:usb:000    delete    upload    upload:usb:000
 *
 * A copy's first line names where the saves go: a user of this PS3 by the 8 digits of their home
 * folder, or a USB device by the 3 digits of its /dev_usb name. A delete serves a save's Delete,
 * a game folder's Delete and Delete Multiple alike. An upload copies saves of the console to the
 * cloud: the logged-in user's own, or a USB device's, named by its 3 digits.
 * @{
 */
#define APP_ACTION_COPY_TO_USER "copy:user:"
#define APP_ACTION_COPY_TO_USB "copy:usb:"
#define APP_ACTION_DELETE_SAVES "delete"
#define APP_ACTION_UPLOAD_SAVES "upload"
#define APP_ACTION_UPLOAD_FROM_USB "upload:usb:"
/** @} */

/**
 * Put before a save's name when the user chose, on the conflict page or the overwrite question, to
 * replace the destination's save of the same name: the cloud's, the logged-in user's or a USB
 * device's; the app does not ask about that save again.
 */
#define APP_ACTION_OVERWRITE_MARK "+"

/**
 * The app's copy action's first line for a destination: "copy:user:<8 digits>" or
 * "copy:usb:<3 digits>".
 * @param where a user of this PS3 or a USB device
 * @param text receives the line, NUL-ended
 * @param room text's bytes
 * @return the line's length; 0 when it does not fit
 */
size_t app_action_copy_line(const destination *where, char *text, size_t room);

/**
 * The app's upload action's first line for where the saves are: "upload" for the logged-in user's,
 * "upload:usb:<3 digits>" for a USB device's.
 * @param source the saves' place; any kind but DESTINATION_USB means the logged-in user's
 * @param text receives the line, NUL-ended
 * @param room text's bytes
 * @return the line's length; 0 when it does not fit
 */
size_t app_action_upload_line(const destination *source, char *text, size_t room);

/**
 * Writes the action file (CSU_ACTION_FILE) for several saves: its first line, then the names of
 * the batch's selected saves, each marked when the user chose to replace the destination's save of
 * its name. The write replaces an older action file; a failed write leaves no action file. Nothing
 * is written when a name is not one a save folder can have, as such a text could add a line of its
 * own to the action.
 * @param first_line one of the actions for several saves, with its destination for a copy
 * @param saves the batch; its selected saves are written
 * @return 1 when it was written, and the app is to start; else 0
 */
int app_action_write_batch(const char *first_line, const save_batch *saves);

#endif
