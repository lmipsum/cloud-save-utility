// SPDX-License-Identifier: GPL-3.0-or-later
#include "group_icon.h"

/** From 16:9 on, an image is wide, as the utility tells it (its float 0x3fe38e39). */
#define WIDE_ASPECT (16.0f / 9.0f)
/** A wide icon's width, and any other icon's height, as the utility sizes them. */
#define WIDTH 188.0f
#define HEIGHT 106.0f

group_icon_size group_icon_size_of(float aspect)
{
    const group_icon_size wide = {WIDTH, WIDTH / aspect};
    const group_icon_size other = {aspect * HEIGHT, HEIGHT};
    return aspect >= WIDE_ASPECT ? wide : other;
}
