// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH's own C++ strings, as paf takes and fills them, and the allocator they live on (stubs/
 * allocator/exports.yml). Both string types have Dinkumware's layout: a short text in place, a
 * longer one on the heap.
 */

#ifndef CSU_VSH_TYPES_H
#define CSU_VSH_TYPES_H

#include <stdint.h>

/** VSH std::string: in place up to a capacity of 15, else a pointer to the heap; NUL-ended. */
typedef struct
{
    uint32_t allocator; ///< The allocator's word; the plugins' own strings leave it 0.
    union
    {
        char text[16]; ///< The text while capacity is VSH_STRING_IN_PLACE.
        char *heap;    ///< The text's heap block once capacity is larger.
    } data;
    uint32_t size;     ///< The text's length in chars, without the NUL.
    uint32_t capacity; ///< The most chars data holds, without the NUL.
} vsh_string;

/** A vsh_string's capacity while its text is in place. */
#define VSH_STRING_IN_PLACE 15

/** VSH std::wstring, of UTF-16 units: in place up to a capacity of 7; NUL-ended. */
typedef struct
{
    uint32_t allocator; ///< The allocator's word; the plugins' own strings leave it 0.
    union
    {
        unsigned short text[8]; ///< The text while capacity is VSH_WSTRING_IN_PLACE.
        unsigned short *heap;   ///< The text's heap block once capacity is larger.
    } data;
    uint32_t size;     ///< The text's length in UTF-16 units, without the NUL.
    uint32_t capacity; ///< The most units data holds, without the NUL.
} vsh_wstring;

/** A vsh_wstring's capacity while its text is in place. */
#define VSH_WSTRING_IN_PLACE 7

_Static_assert(sizeof(void *) == 4, "the VSH's pointers are 32-bit");
_Static_assert(sizeof(vsh_string) == 0x1c, "VSH std::string is 0x1c bytes");
_Static_assert(sizeof(vsh_wstring) == 0x1c, "VSH std::wstring is 0x1c bytes");

/** The VSH's operator new, which paf's strings use. */
void *vsh_new(unsigned int size);
/** The VSH's operator delete, for a block vsh_new gave. */
void vsh_delete(void *block);

#endif
