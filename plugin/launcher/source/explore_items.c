// SPDX-License-Identifier: GPL-3.0-or-later
#include "explore_items.h"

#include <stddef.h>

#include "explore_entry.h"
#include "vsh_memory.h"
#include "vtable_hook.h"

/** A made save item's vtable (ELF address; explore_data_delta moves it to the loaded one). */
#define ITEM_VTABLE_ELF 0x285058u
/**
 * An item data object's attribute source, as 0x722cc reads it; a made save item's source is its
 * delegate.
 */
#define ITEM_DELEGATE 8u
/** A savedata-ps3 delegate's vtable (ELF address, as ITEM_VTABLE_ELF). */
#define DELEGATE_VTABLE_ELF 0x284b60u
/** Where a list keeps its holders' vector, begin and end words. */
#define LIST_HOLDERS 0x28u
/** Where a holder keeps its object. */
#define HOLDER_OBJECT 0x1cu
/** A list holds a holder per row: up to the Saved Data Utility's query limit of saves. */
#define LIST_HOLDERS_MAX 2048u
/**
 * @name Getters by vtable slot
 * The focus source's item getter (+0x1c) and the item's attribute getter (+0x08).
 * @{
 */
#define SOURCE_ITEM_SLOT 7
#define ITEM_VALUE_SLOT 2
/** @} */

const char *explore_item_attribute(uint32_t object, const char *key)
{
    typedef void *(*item_getter)(void *source);
    typedef const char *(*value_getter)(void *item, const char *key, int unused);
    const uint32_t source = memory_word(object + ITEM_DELEGATE);
    if (!explore_in_heap(source))
    {
        return NULL;
    }
    void *item = ((item_getter)vtable_hook_slot(memory_word(source), SOURCE_ITEM_SLOT))(
        (void *)(uintptr_t)source);
    if (!explore_in_heap((uint32_t)(uintptr_t)item))
    {
        return NULL;
    }
    return ((value_getter)vtable_hook_slot(memory_word((uint32_t)(uintptr_t)item),
                                           ITEM_VALUE_SLOT))(item, key, 0);
}

int explore_list_holders(uint32_t list, uint32_t *holders)
{
    return explore_in_heap(list)
               ? explore_heap_vector(list + LIST_HOLDERS, 4, LIST_HOLDERS_MAX, holders)
               : -1;
}

uint32_t explore_holder_object(uint32_t holder)
{
    const uint32_t object = explore_in_heap(holder) ? memory_word(holder + HOLDER_OBJECT) : 0;
    return explore_in_heap(object) ? object : 0;
}

uint32_t explore_holder_delegate(uint32_t holder, uint32_t delta)
{
    const uint32_t item = explore_holder_object(holder);
    if (item == 0 || memory_word(item) != ITEM_VTABLE_ELF + delta)
    {
        return 0;
    }
    const uint32_t delegate = memory_word(item + ITEM_DELEGATE);
    return explore_in_heap(delegate) && memory_word(delegate) == DELEGATE_VTABLE_ELF + delta
               ? delegate
               : 0;
}
