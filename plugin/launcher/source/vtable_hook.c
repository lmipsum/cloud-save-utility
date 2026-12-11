// SPDX-License-Identifier: GPL-3.0-or-later
#include "vtable_hook.h"

#include "explore_command.h"
#include "explore_entry.h"
#include "vsh_memory.h"

const void *vtable_hook_slot(uint32_t vtable, int slot)
{
    return (const void *)(uintptr_t)memory_word(vtable + 4u * (uint32_t)slot);
}

int vtable_hook_as_traced(uint32_t vtable, uint32_t delta, uint32_t at, const uint32_t *codes,
                          int slots)
{
    if (memory_word(vtable - 8) != (uint32_t)-at || memory_word(vtable - 4) != 0)
    {
        return 0;
    }
    for (int slot = 0; slot < slots; ++slot)
    {
        const uint32_t descriptor = memory_word(vtable + 4u * (uint32_t)slot);
        const uint32_t *code = explore_code(codes[slot]);
        if (code == NULL || !explore_in_data(descriptor, delta) ||
            memory_word(descriptor) != (uint32_t)(uintptr_t)code)
        {
            return 0;
        }
    }
    return 1;
}

int vtable_hook_thunks_as_traced(uint32_t vtable, const int *slots, size_t count,
                                 const firmware_code_check_word *thunk)
{
    for (size_t i = 0; i < count; ++i)
    {
        const uint32_t *code =
            (const uint32_t *)(uintptr_t)memory_word(memory_word(vtable + 4u * (uint32_t)slots[i]));
        if (!firmware_code_check_matches(code, thunk, 2))
        {
            return 0;
        }
    }
    return 1;
}

void vtable_hook_copy(vtable_block *block, uint32_t vtable, int slots)
{
    block->header[0] = memory_word(vtable - 8);
    block->header[1] = memory_word(vtable - 4);
    for (int slot = 0; slot < slots; ++slot)
    {
        block->slots[slot] = memory_word(vtable + 4u * (uint32_t)slot);
        block->system_slots[slot] = block->slots[slot];
    }
    block->original = vtable;
}

void vtable_hook_restore(vtable_block *block)
{
    for (int slot = 0; slot < VTABLE_HOOK_SLOTS_MAX; ++slot)
    {
        block->slots[slot] = block->system_slots[slot];
    }
}
