// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Where the question whether to overwrite has its Yes and No: under its text, over its contents,
 * the copy's source and destination with the arrow, as the Saved Data Utility's own dialog has
 * them (ps3_savedata_plugin ELF 0x5aca0). vsh::MessageDialog lays its buttons out under the room
 * it leaves for the contents (vsh.self 0x386d24): its row at the dialog's foot, the room's span
 * (the room and the gap above it, 0x38651c) right over the row. Yes and No go to the top of the
 * span, half its gap over them. vsh.self is a fixed-address executable, so its addresses here are
 * run-time addresses; the firmware version they were traced on is not recorded.
 */

#ifndef CSU_OVERWRITE_LAYOUT_H
#define CSU_OVERWRITE_LAYOUT_H

/**
 * The middle of the buttons' row, on the dialog's base plane.
 * @param span_y the middle of the room's span, as the dialog tells it
 * @param span_height the height of the room's span: the room and the gap over it
 * @param contents_height the contents' height, which the room was asked for
 * @param buttons_height the height of the buttons' row: its highest button's
 */
float overwrite_layout_buttons_y(float span_y, float span_height, float contents_height,
                                 float buttons_height);

/**
 * Where a button of a row of two goes across, as the dialog places them (vsh.self 0x387108): the
 * first at the row's left end, the other at its right end.
 * @param row_width both buttons' widths and the gap between them
 * @param width the button's width
 * @param first whether it is the first, Yes
 */
float overwrite_layout_button_x(float row_width, float width, int first);

#endif
