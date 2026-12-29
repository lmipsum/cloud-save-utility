// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH allocates its objects, and ours, between 0x20000000 and 0x30000000 (4.82/4.88, run-time
 * addresses).
 */
#include "heap_address_file.h"

#include "csu_file.h"
#include "csu_text.h"
#include "sys_prx_for_user.h"

#define HEAP_START 0x20000000u ///< The VSH heap's first address.
#define HEAP_END 0x30000000u   ///< The first address past the VSH's heap.
/** The heap's objects start on a word, so an address off a word is no object's. */
#define HEAP_ALIGNMENT 4u
/** The mark before the hex digits, so that no other text passes for an address. */
#define MARK "csut"
#define MARK_BYTES (sizeof MARK - 1)
/** A file's whole text: the mark and the address's hex digits, without a NUL. */
#define RECORD_BYTES (MARK_BYTES + CSU_HEX_DIGITS)

int heap_address_file_range_valid(uint32_t address, uint32_t size)
{
    return address >= HEAP_START && address < HEAP_END && size < HEAP_END - address;
}

int heap_address_file_valid(uint32_t address, uint32_t size)
{
    return heap_address_file_range_valid(address, size) && (address & (HEAP_ALIGNMENT - 1)) == 0;
}

int heap_address_file_write(const char *path, const void *address)
{
    char text[RECORD_BYTES + 1];
    size_t length = csu_text_append(text, 0, sizeof text, MARK);
    length = heap_address_file_put_hex(text, length, sizeof text, address);
    return length == RECORD_BYTES && csu_write_file(path, text);
}

void *heap_address_file_read(const char *path, uint32_t size)
{
    char text[RECORD_BYTES + 1];
    if (csu_read_file(path, text, sizeof text) != RECORD_BYTES)
    {
        return NULL;
    }
    if (_sys_strncmp(text, MARK, _sys_strlen(MARK)) != 0)
    {
        return NULL;
    }
    int valid = 1;
    const uint32_t address = csu_text_get_hex(text + MARK_BYTES, &valid);
    return valid && heap_address_file_valid(address, size) ? (void *)(uintptr_t)address : NULL;
}

size_t heap_address_file_put_hex(char *text, size_t length, size_t room, const void *address)
{
    if (length + CSU_HEX_DIGITS >= room)
    {
        return length;
    }
    length = csu_text_put_hex(text, length, (uint32_t)(uintptr_t)address);
    text[length] = '\0';
    return length;
}
