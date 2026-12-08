// SPDX-License-Identifier: GPL-3.0-or-later
// Small whole-file helpers; the modules link no C library that would have them.

#ifndef CSU_FILE_H
#define CSU_FILE_H

#include <stdint.h>

/**
 * Reads a whole small file into a buffer, NUL-ended; what does not fit is left out.
 * @param room the buffer's bytes
 * @return the bytes read, room - 1 when the file may not have fit; -1 when the file cannot be read
 *         or there is no room
 */
int64_t csu_read_file(const char *path, char *buffer, uint64_t room);

/**
 * Writes a text as a whole file, replacing what was there.
 * @return 1 when all of it was written
 */
int csu_write_file(const char *path, const char *text);

/** Whether a file is there. */
int csu_file_exists(const char *path);

#endif
