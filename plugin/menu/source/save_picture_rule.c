// SPDX-License-Identifier: GPL-3.0-or-later
#include "save_picture_rule.h"

#include <stddef.h>

#include "row_index_record.h"

save_picture save_picture_of_row_icon(const char *icon)
{
    save_picture picture = {NULL, SAVE_PICTURE_NO_ICON_TEXTURE};
    if (row_index_record_icon_is_file(icon))
    {
        picture.file = icon;
    }
    else if (icon[0] != '\0')
    {
        picture.texture = icon;
    }
    return picture;
}
