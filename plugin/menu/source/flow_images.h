// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Where a batch's pages decode and keep their images: the thumbnails, the destinations' icons and
 * the overwrite dialog's.
 */

#ifndef CSU_FLOW_IMAGES_H
#define CSU_FLOW_IMAGES_H

#include "batch_flow.h"

/**
 * The heap a view decodes images on: the word at +8 of the view's memory object, which the paf
 * View keeps at +0x14c (firmware version not recorded).
 * @param view the save menu's view
 * @return the heap; NULL when the view has no memory object
 */
void *flow_image_heap(int view);

/**
 * The pool the flow's images are made in, as ps3_savedata_plugin makes its icons and its rows' in
 * one pool of a megabyte (its "surf_sdu_delete_dialog"); made the first time, in paf's job, and
 * freed with the flow (batch_flow_release).
 * @param flow the open flow
 * @return NULL when there was no room for it
 */
void *flow_image_pool(batch_flow *flow);

#endif
