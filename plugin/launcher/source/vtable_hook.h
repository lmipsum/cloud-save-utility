// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The copies of explore_plugin's vtables the Saved Data Utility hook gives its objects
 * (sdu_hook.h): a vtable, checked to be as traced, is copied onto the VSH's heap with some of its
 * slots the hook's, and an object is hooked by pointing it to the copy. The copy keeps the system's
 * slots, which the hook's release puts back for any object still pointing to it. A vtable here is
 * the run-time address of its first slot (ELF address + explore_data_delta); each slot holds the
 * address of a function descriptor. The functions run in paf's job, as the hook does.
 */

#ifndef CSU_VTABLE_HOOK_H
#define CSU_VTABLE_HOOK_H

#include <stddef.h>
#include <stdint.h>

#include "firmware_code_check.h"

/** The most slots of a vtable the hook copies: the folder item's. */
#define VTABLE_HOOK_SLOTS_MAX 28

/**
 * A vtable's copy: the two words before its slots, the slots, the original vtable, and the
 * original's slots, which the release puts back into the copy for any object still pointing to it.
 * Slots past the vtable's own count stay 0: explore_plugin never calls them.
 */
typedef struct
{
    /** The two words before the original's slots: minus the interface's offset in its object, 0. */
    uint32_t header[2];
    /** The slots a hooked object points to: the original's, some replaced by the hook's. */
    uint32_t slots[VTABLE_HOOK_SLOTS_MAX];
    /** The original vtable's run-time address. */
    uint32_t original;
    /** The original's slots, as copied. */
    uint32_t system_slots[VTABLE_HOOK_SLOTS_MAX];
} vtable_block;

/**
 * A slot's function of a vtable.
 * @param vtable the vtable's run-time address, its slots' descriptors
 * @param slot the slot's number
 * @return the slot's function descriptor, to be called through a function pointer
 */
const void *vtable_hook_slot(uint32_t vtable, int slot);

/**
 * Whether one of explore_plugin's vtables is as traced: the two words before its slots, then each
 * slot's descriptor, in explore_plugin's data, pointing to the traced function.
 * @param vtable the vtable's run-time address
 * @param delta explore_data_delta's, not 0
 * @param at the offset of the interface the vtable is of, in its object; 0 for the object's own
 * @param codes each slot's function as traced (ELF addresses)
 * @param slots the vtable's slots, the codes' count
 * @return 1 when all is as traced, else 0
 */
int vtable_hook_as_traced(uint32_t vtable, uint32_t delta, uint32_t at, const uint32_t *codes,
                          int slots);

/**
 * Whether the slots the hook wraps start with the thunk traced, the "addi r3, r3, -at; b +4"
 * that finds the object from its interface.
 * @param vtable the vtable's run-time address
 * @param slots the wrapped slots' numbers
 * @param count the wrapped slots' count
 * @param thunk the thunk's words as traced
 * @return 1 when every wrapped slot starts so, else 0
 */
int vtable_hook_thunks_as_traced(uint32_t vtable, const int *slots, size_t count,
                                 const firmware_code_check_word *thunk);

/**
 * Copies a vtable that is as traced: its slots then stay the system's but those set after.
 * @param block receives the copy
 * @param vtable the vtable's run-time address
 * @param slots the vtable's slots; VTABLE_HOOK_SLOTS_MAX at most
 */
void vtable_hook_copy(vtable_block *block, uint32_t vtable, int slots);

/**
 * Gives a copy its system's slots back, for any object still pointing to it.
 * @param block the copy; a block never copied stays all 0
 */
void vtable_hook_restore(vtable_block *block);

#endif
