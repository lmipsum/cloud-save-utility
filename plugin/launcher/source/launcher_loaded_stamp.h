// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Which launcher file runs: the launcher notes the stamp of the file it was loaded from in
 * CSU_LAUNCHER_LOADED, and the app compares the file it brings against that note. An update writes
 * the file anew, while the launcher that runs stays the one the console started with.
 */

#ifndef CSU_LAUNCHER_LOADED_STAMP_H
#define CSU_LAUNCHER_LOADED_STAMP_H

#include <stdint.h>

#include "csu_text.h"

/** A stamp's bytes with its NUL: the size and the change time, a space between them. */
#define LAUNCHER_LOADED_STAMP_BYTES (2 * CSU_HEX_DIGITS + 2)

/**
 * A file's stamp, as the app makes it too (LauncherStamp()): the low 32 bits of its size and of its
 * change time, in hex.
 * @param size the file's size, in bytes
 * @param modified the file's change time, as cellFsStat gives it
 * @param text receives the stamp, NUL-ended; LAUNCHER_LOADED_STAMP_BYTES
 */
void launcher_loaded_stamp_text(uint64_t size, int64_t modified, char *text);

/**
 * Notes the launcher's file, CSU_LAUNCHER_BUNDLED, as the one that runs: writes its stamp to
 * CSU_LAUNCHER_LOADED. On the launcher's thread, once the disk is up.
 * @return 1 when noted; 0 when the file could not be read or the note not written
 */
int launcher_loaded_stamp_note(void);

#endif
