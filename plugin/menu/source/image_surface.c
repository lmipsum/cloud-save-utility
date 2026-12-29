// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * ps3_savedata_plugin (4.82/4.88, ELF addresses) decodes a thumbnail in its image job (0x33fa0),
 * with the
 * request its pages make (0x26a8c: the extent 320 x 176, no other option): paf::Image::Open with
 * format 0, SetExtent with resize type 1, a Surface of 0x68 bytes of the image's mode, its pixels
 * from ToBuffer (decoding option 2 at 0x4000 first, then at 0) copied with a pitch of whole
 * alignment units; the image is destroyed and deleted after. Its job's cancel checks are left
 * out, as the page decodes at once, and so is the colour table it attaches for an image of a
 * palette mode: paf decodes a palette PNG into the same mode as a truecolour one (mode 4 for both,
 * measured).
 * An image of another size is decoded the same way, at its own extent.
 * A surface of RGBA pixels is made as paf makes one for a PNG it decodes: mode 4, layout word 1,
 * the pixels in order 1 and in the same byte order, R, G, B, A (measured on a decoded icon).
 */
#include "image_surface.h"

#include <stddef.h>
#include <stdint.h>

#include "paf.h"
#include "paf_surface.h"
#include "vsh_types.h"
#include "vtable.h"

/** @name A save icon's size in pixels @{ */
#define ICON_WIDTH 320
#define ICON_HEIGHT 176
/** @} */
/** @name The system's decode request (see above) @{ */
#define IMAGE_FORMAT_ANY 0
#define RESIZE_TYPE 1
#define WHOLE_BUFFER 1
#define DECODE_OPTION 2
#define DECODE_OPTION_FIRST 0x4000
#define DECODE_OPTION_AGAIN 0
/** @} */
/** A paf::Surface's bytes. */
#define SURFACE_BYTES 0x68
/** @name The surface's other constructor arguments, the system's: its order, a flag, a count @{ */
#define SURFACE_ORDER 1
#define SURFACE_FLAG 0
#define SURFACE_COUNT 1
/** @} */
/** @name A copy into the whole surface: from its start, every row @{ */
#define COPY_AT 0
#define COPY_ALL_ROWS (-1)
/** @} */
/**
 * @name paf::Image's fields the system reads, by offset
 * Its attributes (width and height first), the word it hands the surface's constructor, its mode,
 * its pixels' order and the alignment of a row of its pixels.
 * @{
 */
#define IMAGE_ATTR 0x2c
#define IMAGE_WIDTH 0x2c
#define IMAGE_HEIGHT 0x30
#define IMAGE_LAYOUT 0x10
#define IMAGE_MODE 0x64
#define IMAGE_ORDER 0x68
#define IMAGE_ROW_ALIGNMENT 0x74
/** @} */
/** @name A surface of RGBA pixels, as paf makes one for a decoded PNG (see above) @{ */
#define RGBA_MODE 4
#define RGBA_LAYOUT 1
#define RGBA_ORDER 1
/** @} */

/** What Image::ToBuffer gives. */
typedef struct
{
    const void *data;
    uint32_t bytes;
} image_buffer;

/** A halfword of a paf object. */
static uint32_t object_half(const void *object, uint32_t offset)
{
    return *(const volatile uint16_t *)((uintptr_t)object + offset);
}

/** The image's pixels, with the decoding options the system tries; data NULL without. */
static image_buffer image_pixels(void *image)
{
    void *attr = (void *)((uintptr_t)image + IMAGE_ATTR);
    image_buffer pixels = {NULL, 0};
    ImageAttr_SetDecOption(attr, DECODE_OPTION, DECODE_OPTION_FIRST);
    Image_ToBuffer(&pixels, image, WHOLE_BUFFER);
    if (pixels.data == NULL)
    {
        ImageAttr_SetDecOption(attr, DECODE_OPTION, DECODE_OPTION_AGAIN);
        Image_ToBuffer(&pixels, image, WHOLE_BUFFER);
    }
    return pixels;
}

/** Copies the image's pixels, a row the given width, into the surface; 0 when it had none. */
static int copy_pixels(void *surface, void *image, int width)
{
    const image_buffer pixels = image_pixels(image);
    const int alignment = (int)object_half(image, IMAGE_ROW_ALIGNMENT);
    if (pixels.data == NULL || alignment <= 0)
    {
        return 0;
    }
    const int row = SurfaceBase_PixelsToBytes(surface, width);
    const int pitch = (row + alignment - 1) / alignment * alignment;
    Surface_Copy(surface, COPY_AT, pixels.data, (int)object_word(image, IMAGE_ORDER), pitch,
                 COPY_ALL_ROWS);
    return 1;
}

/** A surface of the image's mode and the given size, its pixels the image's; NULL if not. */
static void *image_surface(void *image, void *pool, int width, int height)
{
    void *surface = Surface_new(SURFACE_BYTES);
    if (surface == NULL)
    {
        return NULL;
    }
    Surface_ctor(surface, pool, width, height, (int)object_word(image, IMAGE_MODE), SURFACE_ORDER,
                 SURFACE_FLAG, (int)object_word(image, IMAGE_LAYOUT), SURFACE_COUNT);
    surface_retain(surface);
    if (!copy_pixels(surface, image, width))
    {
        surface_release(surface);
        return NULL;
    }
    return surface;
}

/**
 * Decodes an image file into a surface of a pool, sized to the given extent; NULL keeps the
 * image's own size.
 */
static void *load(const char *path, void *heap, void *pool, const int *extent)
{
    void *image = Image_Open(path, heap, IMAGE_FORMAT_ANY, 0, 0);
    if (image == NULL)
    {
        return NULL;
    }
    void *surface = NULL;
    const int image_width = (int32_t)object_word(image, IMAGE_WIDTH);
    const int image_height = (int32_t)object_word(image, IMAGE_HEIGHT);
    if (image_width > 0 && image_height > 0)
    {
        const int size[2] = {extent != NULL ? extent[0] : image_width,
                             extent != NULL ? extent[1] : image_height};
        Image_SetExtent(image, size, RESIZE_TYPE);
        surface = image_surface(image, pool, size[0], size[1]);
    }
    Image_dtor(image);
    vsh_delete(image);
    return surface;
}

void *image_surface_load(const char *path, void *heap, void *pool)
{
    static const int icon_extent[2] = {ICON_WIDTH, ICON_HEIGHT};
    return load(path, heap, pool, icon_extent);
}

void *image_surface_load_whole(const char *path, void *heap, void *pool)
{
    return load(path, heap, pool, NULL);
}

void *image_surface_from_rgba(const void *pixels, int width, int height, int pitch, void *pool)
{
    void *surface = Surface_new(SURFACE_BYTES);
    if (surface == NULL)
    {
        return NULL;
    }
    Surface_ctor(surface, pool, width, height, RGBA_MODE, SURFACE_ORDER, SURFACE_FLAG, RGBA_LAYOUT,
                 SURFACE_COUNT);
    surface_retain(surface);
    Surface_Copy(surface, COPY_AT, pixels, RGBA_ORDER, pitch, COPY_ALL_ROWS);
    return surface;
}
