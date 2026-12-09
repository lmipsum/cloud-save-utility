// SPDX-License-Identifier: GPL-3.0-or-later
// Which launcher file runs: the launcher notes the file it was loaded from in CSU_LAUNCHER_LOADED,
// and the app holds the file it brings against it, as an update writes the file anew while the
// launcher that runs stays the one the console started with.

#ifndef CSU_LOADED_STAMP_H
#define CSU_LOADED_STAMP_H

#include <stdint.h>

#include "csu_text.h"

/** A stamp's bytes with its NUL: the size and the change time, a space between them. */
#define LOADED_STAMP_BYTES (2 * CSU_HEX_DIGITS + 2)

/**
 * A file's stamp, as the app makes it too (LauncherStamp()): the low words of its size and of its
 * change time, in hex.
 * @param text receives it, LOADED_STAMP_BYTES
 */
void loaded_stamp_text(uint64_t size, int64_t modified, char *text);

/**
 * Notes the launcher's file, CSU_LAUNCHER_BUNDLED, as the one that runs.
 * @return 0 when it could not be read or the note not written
 */
int loaded_stamp_note(void);

#endif
