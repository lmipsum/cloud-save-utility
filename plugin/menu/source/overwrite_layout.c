// SPDX-License-Identifier: GPL-3.0-or-later
#include "overwrite_layout.h"

float overwrite_layout_buttons_y(float span_y, float span_height, float contents_height,
                                 float buttons_height)
{
    const float gap = span_height > contents_height ? span_height - contents_height : 0.0f;
    const float top = span_y + span_height * 0.5f;
    return top - gap * 0.5f - buttons_height * 0.5f;
}

float overwrite_layout_button_x(float row_width, float width, int first)
{
    const float x = (row_width - width) * 0.5f;
    return first ? -x : x;
}
