// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The images of the Saved Data Utility's overwrite question that only its own view has, read from
 * its RCO file in dev_flash, read-only, into surfaces as the utility shows them. A file that is
 * missing or other than the traced one gives no image; only one that cannot be opened is logged.
 */

#ifndef CSU_SDU_IMAGES_H
#define CSU_SDU_IMAGES_H

/** The images, by their index. */
enum sdu_image
{
    /** The arrow of its overwrite question, from the copy's source to its destination. */
    SDU_IMAGE_ARROW,
    /** The PS3's icon of a medium, the copy's source of this PS3's saves. */
    SDU_IMAGE_PS3,
    SDU_IMAGE_COUNT,
};

/**
 * Reads the images into surfaces of a pool. Reads the RCO file in the caller's thread; the
 * overwrite question's layout calls it in paf's job.
 * @param pool the pool the surfaces are made in (flow_images.h)
 * @param surfaces receives a surface for each image, with one reference counted
 *        (surface_release); NULL for one that could not be read
 */
void sdu_images_load(void *pool, void *surfaces[SDU_IMAGE_COUNT]);

#endif
