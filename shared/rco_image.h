// SPDX-License-Identifier: GPL-3.0-or-later
// An image of a system plugin's RCO file read by its label, as the plugin itself has it: the
// file's tree, zlib-compressed, lists its images, each a zlib-compressed GIM. Only a GIM of 32-bit
// RGBA pixels or of DXT5 blocks, decoded, is taken; anything else, or any field out of the file's
// bounds, reads as no image.

#ifndef CSU_RCO_IMAGE_H
#define CSU_RCO_IMAGE_H

#include <stddef.h>
#include <stdint.h>

/** Where an RCO file is read from, and the memory its parts are inflated into. */
typedef struct
{
    /** Reads bytes of the file at an offset; 1 when all of them were read. */
    int (*read)(void *file, uint32_t offset, void *buffer, uint32_t bytes);
    /** Allocates a block; NULL when there is no room. */
    void *(*allocate)(uint32_t bytes);
    /** Frees a block of allocate's. */
    void (*release)(void *block);
    void *file;
} rco_source;

/** An image's pixels: rows of R, G, B and A bytes, a pitch apart. */
typedef struct
{
    /**
     * The inflated GIM, or the decoded pixels, the pixels are in, freed with rco_image_free; NULL
     * for no image.
     */
    uint8_t *block;
    const uint8_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
} rco_image;

/**
 * Reads images of an RCO file by their labels, inflating its tree once.
 * @param source the file and the memory the images are read into
 * @param labels the images' labels
 * @param count how many labels and images there are
 * @param images receives one image for each label; an image the file has not, or not as an RGBA
 *        or DXT5 GIM, has no block
 * @return how many of the images were read
 */
size_t rco_image_read(const rco_source *source, const char *const *labels, size_t count,
                      rco_image *images);

/**
 * Frees images rco_image_read made; an image without a block stays so.
 * @param source the source they were read with
 * @param count how many images there are
 */
void rco_image_free(const rco_source *source, rco_image *images, size_t count);

#endif
