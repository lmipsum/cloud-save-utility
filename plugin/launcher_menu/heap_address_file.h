// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * An object's address on the VSH's heap, kept in a file for the other plugin module or a later
 * round: a mark, so that no other text passes for one, then the address as hex. An address read
 * back is taken only when it is an aligned one on the VSH's heap with room for the object.
 */

#ifndef CSU_HEAP_ADDRESS_FILE_H
#define CSU_HEAP_ADDRESS_FILE_H

#include <stddef.h>
#include <stdint.h>

/**
 * Whether the bytes from address to address + size lie on the VSH's heap (heap_address_file.c).
 * The address must be on the heap, and address + size must lie strictly before the heap's end: a
 * range that ends exactly at the heap's end is refused. A size of 0 passes for any address on the
 * heap.
 * @param address the range's first byte
 * @param size the range's length in bytes
 * @return 1 when the range passes, else 0
 */
int heap_address_file_range_valid(uint32_t address, uint32_t size);

/**
 * Whether an object can start at an address: the address is 4-byte aligned, and the object's
 * bytes pass heap_address_file_range_valid.
 * @param address the object's first byte
 * @param size the object's length in bytes
 * @return 1 when it can, else 0
 */
int heap_address_file_valid(uint32_t address, uint32_t size);

/**
 * Writes an address, marked, to a file, which then holds only that.
 * @param path the file, written anew
 * @param address the address to keep
 * @return 1 when written whole, else 0
 */
int heap_address_file_write(const char *path, const void *address);

/**
 * The address a file holds, as heap_address_file_write wrote it.
 * @param path the file to read
 * @param size the object's bytes, which must fit on the heap from there (heap_address_file_valid)
 * @return NULL when the file is missing, not as written, or the address is not a valid one
 */
void *heap_address_file_read(const char *path, uint32_t size);

/**
 * Appends an address's hex digits, without the mark, as a file's name can carry it. Appends
 * nothing when the digits and the NUL do not fit.
 * @param text the text to append to; NUL-ended after the digits when they are appended
 * @param length the text's length before the call
 * @param room the text's buffer size in bytes
 * @param address the address to append
 * @return the text's new length
 */
size_t heap_address_file_put_hex(char *text, size_t length, size_t room, const void *address);

#endif
