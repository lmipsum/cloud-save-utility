// SPDX-License-Identifier: GPL-3.0-or-later
// A save's icon file, or another image file, decoded into a paf surface, as the Saved Data Utility
// decodes its thumbnails; and a surface of pixels decoded already.

#ifndef CSU_IMAGE_SURFACE_H
#define CSU_IMAGE_SURFACE_H

/**
 * Decodes an image file, sized to a save icon's 320 x 176, into a surface of a pool.
 * @param heap the malloc_state paf decodes on
 * @return the surface with one reference counted (surface_release); NULL when it could not
 */
void *image_surface_load(const char *path, void *heap, void *pool);

/**
 * Decodes an image file, at its own size, into a surface of a pool.
 * @param heap the malloc_state paf decodes on
 * @return the surface with one reference counted (surface_release); NULL when it could not
 */
void *image_surface_load_whole(const char *path, void *heap, void *pool);

/**
 * A surface of a pool with a copy of RGBA pixels, R, G, B and A a byte each.
 * @param pitch the bytes from a row of the pixels to the next
 * @return the surface with one reference counted (surface_release); NULL when there was no room
 */
void *image_surface_from_rgba(const void *pixels, int width, int height, int pitch, void *pool);

#endif
