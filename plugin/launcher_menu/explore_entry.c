// SPDX-License-Identifier: GPL-3.0-or-later
#include "explore_entry.h"

#include <stddef.h>

#include "explore_command.h"
#include "firmware_code_check.h"
#include "heap_address_file.h"
#include "ppu_code.h"
#include "vsh_memory.h"

/** The display table that interface 1's entry 1 returns (ELF address). */
#define DISPLAY_TABLE_ELF 0x27ae88u
/** The word that holds the category manager's address (ELF address). */
#define CATEGORY_MANAGER_ELF 0x2c96acu
/** The manager's entries vector, a byte offset from the manager. */
#define MANAGER_ENTRIES 4
/** The bytes of one element of the manager's entries vector. */
#define MANAGER_ENTRY_BYTES 0xc
/**
 * @name explore_plugin's data segment, as its ELF has it
 * @{
 */
#define DATA_ELF 0x2792b0u
#define DATA_BYTES 0x4fbd8u
/** @} */
/**
 * Room, in bytes, an object is checked to have behind its address: more than any word read of it.
 */
#define OBJECT_ROOM 256
/** Interface 1, entry 1: lis r3, table@ha; addi r3, r3, table@l; blr. */
static const firmware_code_check_word kTableGetter[] = {
    {0, 0x3c600000u, FIRMWARE_CODE_CHECK_IMMEDIATE},
    {4, 0x38630000u, FIRMWARE_CODE_CHECK_IMMEDIATE},
    {8, 0x4e800020u, FIRMWARE_CODE_CHECK_WHOLE},
};

int explore_in_heap(uint32_t address)
{
    return heap_address_file_valid(address, OBJECT_ROOM);
}

uint32_t explore_data_delta(void)
{
    const void *const *entries = explore_interface(EXPLORE_INTERFACE);
    const function_descriptor *getter =
        entries != NULL ? (const function_descriptor *)entries[EXPLORE_TABLE_GETTER_ENTRY] : NULL;
    if (getter == NULL)
    {
        return 0;
    }
    if (!firmware_code_check_matches((const uint32_t *)(uintptr_t)getter->code, kTableGetter,
                                     sizeof kTableGetter / sizeof kTableGetter[0]))
    {
        return 0;
    }
    typedef const void *(*table_getter)(void);
    const uint32_t table = (uint32_t)(uintptr_t)((table_getter)(const void *)getter)();
    return table - DISPLAY_TABLE_ELF;
}

int explore_in_data(uint32_t address, uint32_t delta)
{
    return (address & 3u) == 0 && address - delta - DATA_ELF < DATA_BYTES;
}

int explore_heap_vector(uint32_t at, uint32_t element, uint32_t most, uint32_t *begin)
{
    *begin = memory_word(at);
    const uint32_t end = memory_word(at + 4);
    if (*begin == end)
    {
        return 0;
    }
    if (!explore_in_heap(*begin) || end < *begin || (end - *begin) % element != 0 ||
        (end - *begin) / element > most)
    {
        return -1;
    }
    return (int)((end - *begin) / element);
}

/**
 * The manager's entries.
 * @param entries receives the address of the vector's first element
 * @return their count; -1 when explore_plugin is not as traced
 */
static int manager_entries(uint32_t *entries)
{
    const uint32_t delta = explore_data_delta();
    const uint32_t manager = delta != 0 ? memory_word(CATEGORY_MANAGER_ELF + delta) : 0;
    return explore_in_heap(manager)
               ? explore_heap_vector(manager + MANAGER_ENTRIES, MANAGER_ENTRY_BYTES,
                                     EXPLORE_ENTRIES_MAX, entries)
               : -1;
}

uint32_t explore_focused_entry(void)
{
    uint32_t entries = 0;
    const int count = manager_entries(&entries);
    for (int i = 0; i < count; ++i)
    {
        const uint32_t entry = memory_word(entries + MANAGER_ENTRY_BYTES * (uint32_t)i);
        if (explore_in_heap(entry) && memory_byte(entry + EXPLORE_ENTRY_FOCUSED) != 0)
        {
            return entry;
        }
    }
    return 0;
}

int explore_entry_kept(uint32_t entry)
{
    uint32_t entries = 0;
    const int count = entry != 0 ? manager_entries(&entries) : -1;
    for (int i = 0; i < count; ++i)
    {
        if (memory_word(entries + MANAGER_ENTRY_BYTES * (uint32_t)i) == entry)
        {
            return 1;
        }
    }
    return 0;
}

int explore_entries(uint32_t *entries, int room)
{
    uint32_t begin = 0;
    const int count = manager_entries(&begin);
    if (count > room)
    {
        return -1;
    }
    for (int i = 0; i < count; ++i)
    {
        entries[i] = memory_word(begin + MANAGER_ENTRY_BYTES * (uint32_t)i);
        if (!explore_in_heap(entries[i]))
        {
            return -1;
        }
    }
    return count;
}
