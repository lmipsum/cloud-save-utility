// SPDX-License-Identifier: GPL-3.0-or-later
// The system's files and databases keep their words big-endian, which a byte at a time reads
// alike on the console and on the PC that runs the tests.

#ifndef CSU_BIG_ENDIAN_H
#define CSU_BIG_ENDIAN_H

#include <stdint.h>

/** The big-endian word four bytes hold; they need no alignment. */
static inline uint32_t big_endian_word(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) |
           bytes[3];
}

#endif
