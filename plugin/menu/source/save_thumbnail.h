// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A save's thumbnail on the list page, as the Saved Data Utility shows one on its pages: the
 * save's own icon when this PS3 has the save, else the system's image of a save; for more than one
 * save, a stack of planes behind it. The functions make and change paf's widgets, so they run in
 * paf's job.
 */

#ifndef CSU_SAVE_THUMBNAIL_H
#define CSU_SAVE_THUMBNAIL_H

#include "batch_flow.h"
#include "save_batch.h"

/**
 * Shows a save's thumbnail, fading it in, or hides it. Its icon is a copy's destination's copy of
 * the save, else the logged-in user's; a save only in the cloud has the system's image. The flow
 * keeps the thumbnail and its memory until it is taken down.
 * @param flow the flow whose list page shows the thumbnail
 * @param save NULL hides the thumbnail
 */
void save_thumbnail_show(batch_flow *flow, const batch_save *save);

/**
 * Stacks planes behind the shown thumbnail, fading them in, as the system's thumbnail of more than
 * one save has them; save_thumbnail_show(NULL) takes them away.
 */
void save_thumbnail_show_stack(batch_flow *flow);

#endif
