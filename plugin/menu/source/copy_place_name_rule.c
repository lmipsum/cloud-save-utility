// SPDX-License-Identifier: GPL-3.0-or-later
#include "copy_place_name_rule.h"

#include "utf8.h"

enum copy_place_form copy_place_name_form(const destination *where, const char *device)
{
    if (where->kind == DESTINATION_CLOUD)
    {
        return COPY_PLACE_CLOUD;
    }
    if (where->kind == DESTINATION_USB)
    {
        return device[0] != '\0' ? COPY_PLACE_USB_TITLE : COPY_PLACE_USB_NUMBER;
    }
    return COPY_PLACE_PS3;
}

void copy_place_name_keep_title(char *kept, size_t room, const char *title)
{
    kept[0] = '\0';
    if (title == NULL)
    {
        return;
    }
    size_t size = 0;
    while (title[size] != '\0' && size < room)
    {
        ++size;
    }
    const size_t fit = utf8_fit(title, size, room);
    for (size_t i = 0; i < fit; ++i)
    {
        kept[i] = title[i];
    }
    kept[fit] = '\0';
}
