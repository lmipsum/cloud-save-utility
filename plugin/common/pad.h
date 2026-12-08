// SPDX-License-Identifier: GPL-3.0-or-later
// The pad's buttons, read from the VSH's own copy of the pad state, so nothing is taken from the
// XMB's input. Where the VSH keeps that copy differs between firmware versions; it is found at run
// time by the code of the VSH's pad poll, as sLaunch finds it.

#ifndef CSU_PAD_H
#define CSU_PAD_H

#include <stdint.h>

/** Where the VSH keeps its pad state; both zero when its code was not recognised. */
typedef struct
{
    /** The last CellPadData the VSH read. */
    uint32_t data;
    /** The word of the buttons held, DIGITAL1 | DIGITAL2 << 8. */
    uint32_t held;
} vsh_pad;

/**
 * Finds the VSH's pad state by reading the VSH's code, which is slow: the launcher does it once
 * as it starts and keeps the result (pad_keep) for the save menu's flows (pad_kept).
 */
vsh_pad pad_find(void);

/**
 * Keeps where the VSH's pad state is, in CSU_PAD_STATE, for the save menu.
 * @return 1 when kept
 */
int pad_keep(const vsh_pad *pad);

/** The pad state the launcher kept; both zero when none was kept or the file is not as written. */
vsh_pad pad_kept(void);

/** Whether the VSH's pad state was found; without it no button ever reads as pressed. */
int pad_found(const vsh_pad *pad);

/**
 * Whether Triangle went down since the last call.
 * @param was_down its state at the last call; updated
 */
int pad_triangle_pressed(const vsh_pad *pad, int *was_down);

/** Whether X or O is down: the buttons that answer a question, whichever of them is Enter. */
int pad_answer_down(const vsh_pad *pad);

#endif
