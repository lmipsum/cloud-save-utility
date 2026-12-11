// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The items of explore_plugin's (4.82/4.88, ELF addresses) open lists, as its own code reaches
 * them: a list's item holders *(list+0x28)..*(list+0x2c) (0x438c4), a holder's object at +0x1c
 * (0x4baa4); a made save item (vtable 0x285058) over its savedata-ps3 delegate (vtable 0x284b60)
 * at +8, which is also an item data object's attribute source (0x722cc). Nothing is written.
 * The callers run in paf's job (the hooks' timer and the hooked vtable slots), where
 * explore_plugin builds and changes these objects.
 */

#ifndef CSU_EXPLORE_ITEMS_H
#define CSU_EXPLORE_ITEMS_H

#include <stdint.h>

/**
 * An attribute of an item data object, as explore_plugin's 0x722cc reads one: the source at +8 (a
 * delegate's is its focused item's), its slot +0x1c the item, the item's slot +8 the value. In
 * paf's job, as it calls explore_plugin's own getters.
 * @param object the item data object's address, a save delegate or a row
 * @param key the attribute's name, NUL-ended
 * @return the value, explore_plugin's own text; NULL when the source or the item is not on the
 *         VSH's heap, or the item has no value
 */
const char *explore_item_attribute(uint32_t object, const char *key);

/**
 * The item holders of a list.
 * @param list the list's address (explore_query.h)
 * @param holders receives the first holder's address; the holders are words, one after another
 * @return their count; -1 when the list is not as traced
 */
int explore_list_holders(uint32_t list, uint32_t *holders);

/**
 * A holder's object.
 * @param holder the holder's address, a word of explore_list_holders' holders
 * @return the object's address; 0 when the holder or its object is not on the VSH's heap
 */
uint32_t explore_holder_object(uint32_t holder);

/**
 * The delegate of a holder's made save item.
 * @param holder the holder's address, a word of explore_list_holders' holders
 * @param delta explore_data_delta's, which moves the traced ELF vtables to where they are loaded
 * @return the delegate's address; 0 when the holder holds another object
 */
uint32_t explore_holder_delegate(uint32_t holder, uint32_t delta);

#endif
