// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The Saved Data Utility's questions whether to overwrite, with the copy's source and destination
 * shown on the dialog, an arrow from one to the other: after "Overwrite and Save" on its conflict
 * page, for the save or all the saves of the copy with a name the destination has; or as the copy
 * of a single save finds the save at the destination, a copy from the cloud then asking again as
 * after the conflict page. Everything here touches paf's widgets or texts and runs in paf's job.
 */

#ifndef CSU_OVERWRITE_DIALOG_H
#define CSU_OVERWRITE_DIALOG_H

#include <stddef.h>

#include "batch_flow.h"
#include "vshcommon.h"

/** The questions, in the order a single save's copy asks them. */
enum overwrite_question
{
    /** Whether to overwrite the destination's save of the name, as a single copy finds it. */
    OVERWRITE_QUESTION_SAME_NAME,
    /**
     * That the destination's save will be lost, with the destination's name: after the first
     * question, or after "Overwrite and Save", for all the saves with "Apply to All".
     */
    OVERWRITE_QUESTION_LOST,
};

/**
 * A question's text.
 * @param flow the copy's flow
 * @param question the question
 * @param units receives it, NUL-ended; empty when the text is missing
 * @param room the units' room
 */
void overwrite_dialog_text(const batch_flow *flow, enum overwrite_question question,
                           unsigned short *units, size_t room);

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
