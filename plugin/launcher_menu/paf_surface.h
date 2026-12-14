// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * paf's surfaces, the images its widgets draw: counted references, and the pools of graphics
 * memory they are made in.
 */

#ifndef CSU_PAF_SURFACE_H
#define CSU_PAF_SURFACE_H

#include <stdint.h>

/** A pool surfaces are made in, and the graphics memory it holds; both NULL when there is none. */
typedef struct
{
    void *area; ///< The GraphicsMemory area.
    void *pool; ///< The paf::SurfacePool over area, on the VSH's heap.
} surface_pool;

/**
 * Makes a pool over an area of graphics memory of a size. In paf's job.
 * @param pool receives the pool; surface_pool_free frees it
 * @param bytes the area's size in bytes
 * @param name the pool's name, as paf keeps it
 * @return 1 when made; 0 when there was no room, and the pool stays empty
 */
int surface_pool_create(surface_pool *pool, uint32_t bytes, const char *name);

/**
 * Frees a pool and its memory, which no surface may use any more; an empty pool stays so.
 * @param pool the pool
 */
void surface_pool_free(surface_pool *pool);

/**
 * Counts a reference to a surface more.
 * @param surface the surface, not NULL
 */
void surface_retain(void *surface);

/**
 * Counts a reference to a surface less: the last deletes it.
 * @param surface the surface; NULL is none
 */
void surface_release(void *surface);

#endif
