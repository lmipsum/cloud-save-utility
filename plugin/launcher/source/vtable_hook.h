// SPDX-License-Identifier: GPL-3.0-or-later
// The copies of explore_plugin's vtables the Saved Data Utility hook gives its objects
// (sdu_hook.h): a vtable, checked to be as traced, is copied onto the VSH's heap with some of its
// slots the hook's, and an object is hooked by pointing it to the copy. The copy keeps the system's
// slots, which the hook's release puts back for any object still pointing to it.

#ifndef CSU_VTABLE_HOOK_H
#define CSU_VTABLE_HOOK_H

#include <stddef.h>
#include <stdint.h>

#include "traced_code.h"

// The most slots of a vtable the hook copies: the folder item's.
#define VTABLE_HOOK_SLOTS_MAX 28

/**
 * A vtable's copy: the two words before its slots, the slots, the original vtable, and the
 * original's slots, which the release puts back into the copy for any object still pointing to it.
 * Slots past the vtable's own count stay 0: explore_plugin never calls them.
 */
typedef struct
{
    uint32_t header[2];
    uint32_t slots[VTABLE_HOOK_SLOTS_MAX];
    uint32_t original;
    uint32_t system_slots[VTABLE_HOOK_SLOTS_MAX];
} vtable_block;

/**
 * A slot's function of a vtable.
 * @param vtable the vtable's address, its slots' descriptors
 * @param slot the slot's number
 */
const void *vtable_hook_slot(uint32_t vtable, int slot);

/**
 * Whether one of explore_plugin's vtables is as traced: the two words before its slots, then each
 * slot's descriptor, in explore_plugin's data, pointing to the traced function.
 * @param vtable the vtable's address
 * @param delta explore_data_delta's
 * @param at the offset of the interface the vtable is of, in its object; 0 for the object's own
 * @param codes each slot's function as traced (ELF addresses)
 * @param slots the vtable's slots, the codes' count
 */
int vtable_hook_as_traced(uint32_t vtable, uint32_t delta, uint32_t at, const uint32_t *codes,
                          int slots);

/**
 * Whether the slots the hook wraps start with the thunk traced, the "addi r3, r3, -at; b +4"
 * that finds the object from its interface.
 * @param vtable the vtable's address
 * @param slots the wrapped slots' numbers
 * @param count the wrapped slots' count
 * @param thunk the thunk's words as traced
 */
int vtable_hook_thunks_as_traced(uint32_t vtable, const int *slots, size_t count,
                                 const traced_word *thunk);

/**
 * Copies a vtable that is as traced: its slots then stay the system's but those set after.
 * @param block receives the copy
 * @param vtable the vtable's address
 * @param slots the vtable's slots; VTABLE_HOOK_SLOTS_MAX at most
 */
void vtable_hook_copy(vtable_block *block, uint32_t vtable, int slots);

/** Gives a copy its system's slots back, for any object still pointing to it. */
void vtable_hook_restore(vtable_block *block);

#endif
