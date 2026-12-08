// SPDX-License-Identifier: GPL-3.0-or-later
// Where a batch's pages decode and keep their images: the thumbnails, the destinations' icons and
// the overwrite dialog's.

#ifndef CSU_FLOW_IMAGES_H
#define CSU_FLOW_IMAGES_H

#include "batch_flow.h"

/** The heap a view decodes images on, the view's memory's +8 (its +0x14c); NULL when none. */
void *flow_image_heap(int view);

/**
 * The pool the flow's images are made in, as ps3_savedata_plugin makes its icons and its rows' in
 * one pool of a megabyte (its "surf_sdu_delete_dialog"); made the first time.
 * @return NULL when there was no room for it
 */
void *flow_image_pool(batch_flow *flow);

#endif
