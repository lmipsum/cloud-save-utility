// SPDX-License-Identifier: GPL-3.0-or-later
// A zlib stream (RFC 1950) of deflate blocks (RFC 1951) inflated into a buffer, as the system's
// RCO files keep their trees and their images. The modules link no zlib, and the tests run this
// code on the PC and under qemu alike.

#ifndef CSU_INFLATE_H
#define CSU_INFLATE_H

#include <stddef.h>
#include <stdint.h>

/**
 * Inflates a whole zlib stream: no preset dictionary, its Adler-32 checked.
 * @param in the stream
 * @param bytes the stream's bytes
 * @param out receives the inflated bytes
 * @param room the out buffer's bytes
 * @param written receives how many bytes were inflated
 * @return 1 when the stream is whole and well-formed and fits the room; 0 if not, and the out
 *         buffer's bytes are undefined
 */
int zlib_inflate(const uint8_t *in, size_t bytes, uint8_t *out, size_t room, size_t *written);

#endif
