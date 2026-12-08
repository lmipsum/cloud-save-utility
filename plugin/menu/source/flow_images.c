// SPDX-License-Identifier: GPL-3.0-or-later
#include "flow_images.h"

#include <stddef.h>
#include <stdint.h>

#include "paf_surface.h"
#include "vtable.h"

#define POOL_BYTES 0x100000
#define POOL_NAME "csu_thumbnail"
#define VIEW_MEMORY 0x14c
#define MEMORY_HEAP 8

void *flow_image_heap(int view)
{
    const uint32_t memory = object_word((const void *)(uintptr_t)view, VIEW_MEMORY);
    return memory != 0
               ? (void *)(uintptr_t)object_word((const void *)(uintptr_t)memory, MEMORY_HEAP)
               : NULL;
}

void *flow_image_pool(batch_flow *flow)
{
    if (flow->thumbnail_pool.pool == NULL &&
        !surface_pool_create(&flow->thumbnail_pool, POOL_BYTES, POOL_NAME))
    {
        return NULL;
    }
    return flow->thumbnail_pool.pool;
}
