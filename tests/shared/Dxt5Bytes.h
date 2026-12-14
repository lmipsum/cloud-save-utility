// SPDX-License-Identifier: GPL-3.0-or-later
// DXT5 blocks as the system's GIMs lay them out, for the tests of their decoding.
#pragma once

#include "ZlibBytes.h"

#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * A DXT5 block: its two alpha ends, its two RGB 5:6:5 colours and each pixel's indexes into them.
 * @param alpha_indexes the first pixels' 3-bit alpha indexes; the other pixels' are 0
 * @param colour_indexes the first pixels' 2-bit colour indexes; the other pixels' are 0
 */
inline Bytes Dxt5Block(std::uint8_t first_alpha, std::uint8_t last_alpha,
                       const std::vector<std::uint32_t> &alpha_indexes, std::uint16_t first_colour,
                       std::uint16_t last_colour, const std::vector<std::uint32_t> &colour_indexes)
{
    Bytes block = {first_alpha, last_alpha};
    std::uint64_t alphas = 0;
    for (std::size_t i = 0; i < alpha_indexes.size(); ++i)
    {
        alphas |= std::uint64_t{alpha_indexes[i]} << (3 * i);
    }
    for (int i = 0; i < 6; ++i)
    {
        block.push_back(static_cast<std::uint8_t>(alphas >> (8 * i)));
    }
    PutLittleHalf(block, first_colour);
    PutLittleHalf(block, last_colour);
    std::uint32_t colours = 0;
    for (std::size_t i = 0; i < colour_indexes.size(); ++i)
    {
        colours |= colour_indexes[i] << (2 * i);
    }
    PutLittleHalf(block, colours & 0xffff);
    PutLittleHalf(block, colours >> 16);
    return block;
}
