// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * How a paf widget shows, set as the Saved Data Utility (ps3_savedata_plugin) sets its own pages'
 * widgets: whether it is shown, its place and size by the system's layout metrics, and its
 * textures. These change live widgets, so they run in paf's job (the VSH's UI thread), where the
 * widgets' pages, timers and callbacks run. The addresses are ELF addresses of
 * ps3_savedata_plugin, or of explore_plugin where it is named; their firmware is not recorded.
 */

#ifndef CSU_WIDGET_LOOK_H
#define CSU_WIDGET_LOOK_H

#include <stddef.h>
#include <stdint.h>

/** Shows or hides a widget at once. */
void widget_set_shown(void *widget, int shown);

/** Whether a widget is shown, as widget_set_shown leaves it. */
int widget_is_shown(const void *widget);

/**
 * Fades a widget's colour to {alpha, alpha, alpha, alpha}, as the Saved Data Utility fades its
 * texts (0x3344).
 */
void widget_fade_to(void *widget, float alpha);

/** Fades a widget's colour as widget_fade_to does, over a time of its own. */
void widget_fade_over(void *widget, float alpha, float milliseconds);

/** Shows a widget, fading it in as the Saved Data Utility fades its pages' parts in. */
void widget_fade_in(void *widget);

/** Makes a widget's colour clear at once, which widget_fade_in fades back. */
void widget_make_clear(void *widget);

/**
 * Starts one of a widget's animations toward a target vec4, as its vtable's +0x13c does.
 * @param widget the widget
 * @param kind the animated property, as 0x01000003 for the fades
 * @param mode the animation's mode, as the system passes it for the property
 * @param target a vec4, 16-byte aligned
 * @param milliseconds the animation's duration
 * @param delay the delay before it starts; the system's fades pass 0
 */
void widget_animate(void *widget, int kind, int mode, const float *target, float milliseconds,
                    float delay);

/**
 * Starts one of a widget's animations by an offset vec4, as its vtable's +0x140 does.
 * @param widget the widget
 * @param kind the animated property
 * @param mode the animation's mode, as the system passes it for the property
 * @param offset a vec4, 16-byte aligned
 * @param milliseconds the animation's duration
 * @param delay the delay before it starts
 */
void widget_animate_offset(void *widget, int kind, int mode, const float *offset,
                           float milliseconds, float delay);

/** Sets a widget's colour at once; colour is a vec4, 16-byte aligned. */
void widget_set_colour(void *widget, const float *colour);

/** Deletes a widget that was made with paf_new, taking it from its parent. */
void widget_delete(void *widget);

/**
 * Places a widget: each of x, y and z is a layout metric's id with its flags in the upper half,
 * as the system's RCOs have them, and the offsets count in the metrics' own units.
 */
void widget_set_layout_position(void *widget, int x, int y, int z, float offset_x, float offset_y);

/** The width of a button's label as laid out; 0 until paf has laid it out. */
float widget_label_width(void *button);

/** The height of a button's label as laid out; 0 until paf has laid it out. */
float widget_label_height(void *button);

/**
 * The widest label of the shown buttons of a column, which the Saved Data Utility lays its button
 * columns out by once paf has measured them all.
 * @return 0 while a shown button's label is not laid out yet, or when none is shown
 */
float widget_widest_label(void *const *buttons, size_t count);

/** Sizes a widget; the arguments are as widget_set_layout_position's. */
void widget_set_layout_size(void *widget, int x, int y, int z, float offset_x, float offset_y);

/**
 * Lays one of a widget's parts out by layout metrics (vtable +0xf0), with no size given, as
 * explore_plugin lays an XMB row's icon (part 0x64) out.
 */
void widget_set_part_layout(void *widget, int part, int x, int y, int z);

/**
 * Lays one of a widget's parts out by layout metrics and a size (vtable +0xf0), as explore_plugin
 * sizes a game folder's icon by the image's aspect (explore_plugin 0xe6434, metrics 0x50000).
 */
void widget_set_part_layout_sized(void *widget, int part, int x, int y, int z, float width,
                                  float height);

/** Sets a surface into a widget's texture slot, which keeps its own reference; NULL empties it. */
void widget_set_texture(void *widget, void *surface, int slot);

/**
 * Sets one of a loaded plugin's textures into a widget's texture slot.
 * @return 1 when the plugin has the texture
 */
int widget_set_plugin_texture(void *widget, const char *plugin, const char *texture, int slot);

/** Sets one of a widget's styles (vtable +0xa8), as the system's code does. */
void widget_set_style(void *widget, int style, int value);

/** Sets one of a widget's style flags (vtable +0xa4), as the system's code does. */
void widget_set_style_flag(void *widget, int style, int value);

/** Sets a style flag of one of a widget's parts (vtable +0xb8), as the system's code does. */
void widget_set_part_style(void *widget, int part, int style, int value);

/** Sets one of a widget's colour styles (vtable +0xb0) to a vec4, 16-byte aligned. */
void widget_set_colour_style(void *widget, int style, const float *colour);

/** Sets one of a widget part's colour styles (vtable +0xc0) to a vec4, 16-byte aligned. */
void widget_set_part_colour_style(void *widget, int part, int style, const float *colour);

/** The mode the system's code hands PhWidget's SetFocus. */
#define WIDGET_FOCUS_MODE 2

/** Gives a widget the input through its own SetFocus (vtable +0x130), as the system's code does. */
void widget_set_focus(void *widget);

/** Sets or clears bits of a widget's flags word (+0x24), as the system's code does. */
void widget_set_flags(void *widget, uint32_t flags, int set);

/** Sets one of a widget's styles that takes a value and a float (vtable +0xec). */
void widget_set_style_with_float(void *widget, int style, int value, float number);

/**
 * Sets a style of one of a widget's parts by a layout metric (vtable +0xf4), as explore_plugin
 * sizes and spaces its Info list's columns.
 * @param widget the widget
 * @param part the part's id
 * @param mode which of the part's styles the metric sets
 * @param metric the layout metric's id
 * @param value an offset in the metric's own units
 */
void widget_set_part_metric_style(void *widget, int part, int mode, int metric, float value);

#endif
