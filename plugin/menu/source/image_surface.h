// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A save's icon file, or another image file, decoded into a paf surface, as the Saved Data Utility
 * decodes its thumbnails; and a surface of pixels decoded already. The callers are the pages, in
 * paf's job; a file is decoded at once, so the job waits for it.
 */

#ifndef CSU_IMAGE_SURFACE_H
#define CSU_IMAGE_SURFACE_H

/**
 * Decodes an image file, sized to a save icon's 320 x 176, into a surface of a pool.
 * @param path the image file's path
 * @param heap the malloc_state paf decodes on
 * @param pool the surface pool the surface is made in
 * @return the surface with one reference counted (surface_release); NULL when it could not
 */
void *image_surface_load(const char *path, void *heap, void *pool);

/**
 * Decodes an image file, at its own size, into a surface of a pool.
 * @param path the image file's path
 * @param heap the malloc_state paf decodes on
 * @param pool the surface pool the surface is made in
 * @return the surface with one reference counted (surface_release); NULL when it could not
 */
void *image_surface_load_whole(const char *path, void *heap, void *pool);

/**
 * A surface of a pool with a copy of RGBA pixels, R, G, B and A a byte each.
 * @param pixels the pixels, row by row
 * @param width the pixels' width
 * @param height the pixels' height
 * @param pitch the bytes from a row of the pixels to the next
 * @param pool the surface pool the surface is made in
 * @return the surface with one reference counted (surface_release); NULL when there was no room
 */
void *image_surface_from_rgba(const void *pixels, int width, int height, int pitch, void *pool);

#endif
