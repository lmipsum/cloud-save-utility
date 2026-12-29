// SPDX-License-Identifier: GPL-3.0-or-later
// Decodes BC3 as Microsoft's Block Compression (Direct3D 10) describes it:
// https://learn.microsoft.com/en-us/windows/win32/direct3d10/d3d10-graphics-programming-guide-resources-block-compression

#include "dxt5.h"

#include <stdint.h>

#define BLOCK_SIDE 4
#define BLOCK_BYTES 16
#define ALPHA_INDEXES 2
#define COLOURS 8
#define COLOUR_INDEXES 12

/** A little-endian field of bytes, up to six of them. */
static uint64_t little_endian(const uint8_t *bytes, int count)
{
    uint64_t value = 0;
    for (int i = count - 1; i >= 0; --i)
    {
        value = (value << 8) | bytes[i];
    }
    return value;
}

/** An RGB 5:6:5 colour's channels widened to 8 bits. */
static void widen(uint32_t colour, uint8_t *rgb)
{
    const uint32_t red = colour >> 11;
    const uint32_t green = (colour >> 5) & 0x3f;
    const uint32_t blue = colour & 0x1f;
    rgb[0] = (uint8_t)((red << 3) | (red >> 2));
    rgb[1] = (uint8_t)((green << 2) | (green >> 4));
    rgb[2] = (uint8_t)((blue << 3) | (blue >> 2));
}

/** A block's eight alpha levels: its two ends, and six or four between them with 0 and 255. */
static void alpha_levels(const uint8_t *block, uint8_t *levels)
{
    const uint32_t first = block[0];
    const uint32_t last = block[1];
    levels[0] = (uint8_t)first;
    levels[1] = (uint8_t)last;
    const uint32_t steps = first > last ? 7 : 5;
    for (uint32_t i = 1; i < steps; ++i)
    {
        levels[i + 1] = (uint8_t)(((steps - i) * first + i * last) / steps);
    }
    if (steps == 5)
    {
        levels[6] = 0;
        levels[7] = 255;
    }
}

/** A block's four colours: its two ends and the two thirds between them. */
static void colours(const uint8_t *block, uint8_t rgb[4][3])
{
    widen((uint32_t)little_endian(block + COLOURS, 2), rgb[0]);
    widen((uint32_t)little_endian(block + COLOURS + 2, 2), rgb[1]);
    for (int channel = 0; channel < 3; ++channel)
    {
        rgb[2][channel] = (uint8_t)((2 * rgb[0][channel] + rgb[1][channel]) / 3);
        rgb[3][channel] = (uint8_t)((rgb[0][channel] + 2 * rgb[1][channel]) / 3);
    }
}

uint32_t dxt5_bytes(uint32_t width, uint32_t height)
{
    return (width + BLOCK_SIDE - 1) / BLOCK_SIDE * ((height + BLOCK_SIDE - 1) / BLOCK_SIDE) *
           BLOCK_BYTES;
}

void dxt5_decode(const uint8_t *blocks, uint32_t width, uint32_t height, uint8_t *rgba)
{
    const uint32_t across = (width + BLOCK_SIDE - 1) / BLOCK_SIDE;
    for (uint32_t top = 0; top < height; top += BLOCK_SIDE)
    {
        for (uint32_t left = 0; left < width; left += BLOCK_SIDE)
        {
            const uint8_t *block =
                blocks + ((top / BLOCK_SIDE) * across + left / BLOCK_SIDE) * BLOCK_BYTES;
            uint8_t levels[8];
            uint8_t rgb[4][3];
            alpha_levels(block, levels);
            colours(block, rgb);
            // Three bits of alpha and two of colour a pixel, the block's first pixel lowest.
            const uint64_t alpha_indexes = little_endian(block + ALPHA_INDEXES, 6);
            const uint32_t colour_indexes = (uint32_t)little_endian(block + COLOUR_INDEXES, 4);
            for (uint32_t i = 0; i < BLOCK_SIDE * BLOCK_SIDE; ++i)
            {
                const uint32_t x = left + i % BLOCK_SIDE;
                const uint32_t y = top + i / BLOCK_SIDE;
                if (x < width && y < height)
                {
                    uint8_t *pixel = rgba + (y * width + x) * 4;
                    const uint8_t *colour = rgb[(colour_indexes >> (2 * i)) & 3];
                    pixel[0] = colour[0];
                    pixel[1] = colour[1];
                    pixel[2] = colour[2];
                    pixel[3] = levels[(alpha_indexes >> (3 * i)) & 7];
                }
            }
        }
    }
}
