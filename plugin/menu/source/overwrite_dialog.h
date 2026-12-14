// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The Saved Data Utility's question whether to overwrite, with the copy's source and destination
 * shown on the dialog, an arrow from one to the other: after "Overwrite and Save" on its conflict
 * page, for the save or all the saves of the copy with a name the destination has; or as the copy
 * of a single save finds the save at the destination. Everything here touches paf's widgets or
 * texts and runs in paf's job.
 */

#ifndef CSU_OVERWRITE_DIALOG_H
#define CSU_OVERWRITE_DIALOG_H

#include <stddef.h>

#include "batch_flow.h"
#include "vshcommon.h"

/**
 * The question's text: a single save's copy's (BATCH_UPLOAD_SAVE); or for the save the conflict
 * page shows, or for all with "Apply to All", the destination's name in it.
 * @param flow the copy's flow
 * @param units receives it, NUL-ended; empty when the text is missing
 * @param room the units' room
 */
void overwrite_dialog_text(const batch_flow *flow, unsigned short *units, size_t room);

/**
 * The room the question's dialog needs under its text for what overwrite_dialog_on_room adds:
 * from the top of the media to the foot of the destination's name; 0 without the layout's
 * metrics.
 */
float overwrite_dialog_room(void);

/**
 * The question's dialog's layout (question_layout), each time the dialog lays itself out: moves
 * Yes and No under the text and, the first time, lays the copy's source and destination and the
 * arrow out under them, in the room of the open flow's overwrite_dialog; a part whose image or text
 * cannot be had is left out, and logged.
 * @param room where the dialog placed the room
 * @param data the number of the flow's question it is for (batch_flow's overwrite.number)
 */
void overwrite_dialog_on_room(message_dialog_room room, void *data);

#endif
