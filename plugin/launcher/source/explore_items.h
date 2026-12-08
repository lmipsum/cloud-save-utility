// SPDX-License-Identifier: GPL-3.0-or-later
// The items of explore_plugin's (4.82/4.88, ELF addresses) open lists, as its own code reaches
// them: a list's item holders *(list+0x28)..*(list+0x2c) (0x438c4), a holder's object at +0x1c
// (0x4baa4); a made save item (vtable 0x285058) over its savedata-ps3 delegate (vtable 0x284b60)
// at +8, which is also an item data object's attribute source (0x722cc). Nothing is written.

#ifndef CSU_EXPLORE_ITEMS_H
#define CSU_EXPLORE_ITEMS_H

#include <stdint.h>

/**
 * An attribute of an item data object, as explore_plugin's 0x722cc reads one: the source at +8 (a
 * delegate's is its focused item's), its slot +0x1c the item, the item's slot +8 the value.
 * @return NULL when it has none
 */
const char *explore_item_attribute(uint32_t object, const char *key);

/**
 * The item holders of a list.
 * @param holders receives the first's address
 * @return their count; -1 when the list is not as traced
 */
int explore_list_holders(uint32_t list, uint32_t *holders);

/** A holder's object; 0 when the holder or its object is not on explore_plugin's heap. */
uint32_t explore_holder_object(uint32_t holder);

/**
 * The delegate of a holder's made save item.
 * @param delta explore_data_delta's
 * @return 0 when it holds another object
 */
uint32_t explore_holder_delegate(uint32_t holder, uint32_t delta);

#endif
