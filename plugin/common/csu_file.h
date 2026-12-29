// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Small whole-file helpers; the modules link no C library that would have them. Each call blocks
 * on lv2's file system and opens and closes its file itself.
 */

#ifndef CSU_FILE_H
#define CSU_FILE_H

#include <stdint.h>

/**
 * Reads a whole small file into a buffer, NUL-ended; what does not fit is left out.
 * @param path the file's path
 * @param buffer receives the file's bytes and a NUL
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

/**
 * Adds a text and a line end at the end of a file, which it makes when it is not there.
 * @return 1 when all of it was written
 */
int csu_append_line(const char *path, const char *text);

/**
 * Deletes a file; one that is not there is as good as deleted.
 * @return 1 when the file is gone
 */
int csu_remove_file(const char *path);

/** Whether a file is there. */
int csu_file_exists(const char *path);

/**
 * Makes a folder in one that is there; one already there is as good as made.
 * @param directory the folder's path, ending in a slash
 * @return 1 when the folder is there
 */
int csu_make_directory(const char *directory);

/**
 * Deletes a folder's files, then the folder; one that is not there is as good as deleted. A folder
 * in it is no file: it stays, and so does the folder.
 * @param directory the folder's path, ending in a slash
 * @return 1 when the folder is gone
 */
int csu_remove_directory(const char *directory);

#endif
