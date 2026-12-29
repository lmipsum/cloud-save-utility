// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Setting a text part of a paf widget, as explore_plugin sets its lists' row texts. These change
 * live widgets, so they run in paf's job (the VSH's UI thread).
 */

#ifndef CSU_WIDGET_TEXT_H
#define CSU_WIDGET_TEXT_H

#include "vsh_types.h"

/** The most units widget_set_text passes on, with the NUL; more are left out. */
#define WIDGET_TEXT_UNITS 128

/**
 * Sets one of a widget's text parts through its SetText (vtable +0x118), which copies the text.
 * @param widget the widget
 * @param part the part's id; a list's row part is (row << 16) | the part
 * @param text UTF-16, NUL-ended; more than WIDGET_TEXT_UNITS - 1 units are left out
 */
void widget_set_text(void *widget, int part, const unsigned short *text);

/**
 * As widget_set_text, for a UTF-8 text of any length, converted on the VSH's heap.
 * @return 0 when the heap had no room, and the part is unchanged
 */
int widget_set_utf8(void *widget, int part, const char *text);

/** Takes a text as paf's setters take one: an object, a part and the string, which it copies. */
typedef void (*wstring_setter)(void *object, int part, const vsh_wstring *text);

/**
 * Hands a UTF-8 text of any length to a setter as a VSH std::wstring, converted on the VSH's heap.
 * @param set the setter
 * @param object the setter's object
 * @param part the setter's part
 * @param text UTF-8, NUL-ended
 * @return 0 when the heap had no room, and the setter was not called
 */
int wstring_set_utf8(wstring_setter set, void *object, int part, const char *text);

#endif
