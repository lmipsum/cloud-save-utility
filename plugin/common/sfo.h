// SPDX-License-Identifier: GPL-3.0-or-later
// What the plugins read of a save's PARAM.SFO, from its bytes alone: nothing is read past them,
// whatever they hold.

#ifndef CSU_SFO_H
#define CSU_SFO_H

#include <stddef.h>
#include <stdint.h>

// The most bytes of a PARAM.SFO's TITLE.
#define SFO_TITLE_MAX 127

/** Whether the bytes start as a PARAM.SFO does: its magic and a whole header. */
int sfo_is_param_sfo(const uint8_t *sfo, size_t bytes);

/**
 * Whether a PARAM.SFO's attributes forbid copying its save (CELL_SAVEDATA_ATTR_NODUPLICATE).
 * @return 0 as well when the bytes are no PARAM.SFO, or have no attributes
 */
int sfo_locked(const uint8_t *sfo, size_t bytes);

/**
 * A PARAM.SFO's TITLE, the game's title, UTF-8 as the PARAM.SFO has it, NUL-ended.
 * @param room the title's room; a longer title is cut
 * @return its bytes; 0, and the title empty, when the bytes have none
 */
size_t sfo_title(const uint8_t *sfo, size_t bytes, char *title, size_t room);

#endif
