// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>

/** A picture: rows of R, G, B and A bytes, width * 4 of them apart. */
struct Picture
{
    unsigned width = 0;
    unsigned height = 0;
    std::vector<unsigned char> rgba;
};
