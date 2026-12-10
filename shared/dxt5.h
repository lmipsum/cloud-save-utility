// SPDX-License-Identifier: GPL-3.0-or-later
// DXT5 (BC3) pixels, as the system's RCOs keep some of their GIMs: 4 x 4 pixel blocks of 16
// bytes, eight alpha levels and four colours each, a block's fields little-endian.

#ifndef CSU_DXT5_H
#define CSU_DXT5_H

#include <stdint.h>

/** The bytes of a picture's blocks, row of blocks after row; the edge blocks overhang it. */
uint32_t dxt5_bytes(uint32_t width, uint32_t height);

/**
 * Decodes a picture's blocks into R, G, B and A bytes, rows width * 4 bytes apart.
 * @param blocks dxt5_bytes of them
 * @param rgba room for width * height * 4 bytes
 */
void dxt5_decode(const uint8_t *blocks, uint32_t width, uint32_t height, uint8_t *rgba);

#endif
