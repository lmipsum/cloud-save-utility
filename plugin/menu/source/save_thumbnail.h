// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A save's thumbnail on the list page, as the Saved Data Utility shows one on its pages: a save in
 * the cloud shows its XMB row's icon (save_picture_rule.h), a file or explore_plugin's texture; a
 * save of the console's own, which an upload shows, its ICON0.PNG at the place it is copied from,
 * else the system's picture; for more than one save, a stack of planes behind it. The functions
 * make and change paf's widgets, so they run in paf's job.
 */

#ifndef CSU_SAVE_THUMBNAIL_H
#define CSU_SAVE_THUMBNAIL_H

#include "batch_flow.h"
#include "save_batch.h"

/**
 * Shows a save's thumbnail, fading it in, or hides it: its XMB row's icon, or on an upload the
 * save's own ICON0.PNG at its source. The flow keeps the thumbnail and its memory until it is taken
 * down.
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
