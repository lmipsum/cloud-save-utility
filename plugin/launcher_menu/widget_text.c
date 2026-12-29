// SPDX-License-Identifier: GPL-3.0-or-later
#include "widget_text.h"

#include <stddef.h>
#include <stdint.h>

#include "sys_prx_for_user.h"
#include "utf8.h"
#include "vsh_types.h"
#include "vtable.h"

#define SET_TEXT_SLOT 0x118

/** Hands units that are NUL-ended at length to a setter, as a string of their own. */
static void set_units(wstring_setter set, void *object, int part, unsigned short *units,
                      uint32_t length)
{
    // The setters copy the string, so a longer text may point at the caller's buffer as its heap.
    vsh_wstring text = {0, {{0}}, length, VSH_WSTRING_IN_PLACE};
    if (length <= VSH_WSTRING_IN_PLACE)
    {
        _sys_memcpy(text.data.text, units, (length + 1) * sizeof *units);
    }
    else
    {
        text.data.heap = units;
        text.capacity = length;
    }
    set(object, part, &text);
}

/** A widget's SetText (vtable +0x118), as a wstring_setter. */
static void set_widget_text(void *widget, int part, const vsh_wstring *text)
{
    typedef int (*set_text)(void *widget, const vsh_wstring *text, int part);
    ((set_text)virtual_function(widget, SET_TEXT_SLOT))(widget, text, part);
}

void widget_set_text(void *widget, int part, const unsigned short *text)
{
    unsigned short units[WIDGET_TEXT_UNITS];
    const size_t length = utf16_copy(units, WIDGET_TEXT_UNITS, text);
    set_units(set_widget_text, widget, part, units, (uint32_t)length);
}

int wstring_set_utf8(wstring_setter set, void *object, int part, const char *text)
{
    const size_t bytes = _sys_strlen(text);
    // A character takes at most as many UTF-16 units as it has UTF-8 bytes.
    const size_t room = bytes + 1;
    unsigned short *units = (unsigned short *)vsh_new((unsigned int)(room * sizeof *units));
    if (units == NULL)
    {
        return 0;
    }
    const size_t length = utf16_from_utf8(text, units, room);
    set_units(set, object, part, units, (uint32_t)length);
    vsh_delete(units);
    return 1;
}

int widget_set_utf8(void *widget, int part, const char *text)
{
    return wstring_set_utf8(set_widget_text, widget, part, text);
}
