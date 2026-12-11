// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Built only with CSU_PLUGIN_LOG; see csu_log.h.
 */
#include "csu_log.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "sys_prx_for_user.h"

/** A line's bytes; a longer text is cut, so that the value and the line end still fit. */
#define LINE_BYTES 160
/** The room kept for the value: a space and CSU_HEX_DIGITS digits, with a byte to spare. */
#define VALUE_BYTES 10

/** Appends a line to the log file: the text, then the value in hex when with_value is set. */
static void append_line(const char *text, uint32_t value, int with_value)
{
    char line[LINE_BYTES];
    const size_t most = sizeof line - VALUE_BYTES - 1;
    size_t length = _sys_strlen(text);
    length = length < most ? length : most;
    _sys_memcpy(line, text, length);
    if (with_value)
    {
        line[length++] = ' ';
        length = csu_text_put_hex(line, length, value);
    }
    line[length++] = '\n';
    int file;
    if (cellFsOpen(CSU_LOG_FILE, CELL_FS_O_WRONLY | CELL_FS_O_CREAT | CELL_FS_O_APPEND, &file, NULL,
                   0) == 0)
    {
        uint64_t written = 0;
        cellFsWrite(file, line, length, &written);
        cellFsClose(file);
    }
}

void csu_log(const char *text)
{
    append_line(text, 0, 0);
}

void csu_log_value(const char *text, uint32_t value)
{
    append_line(text, value, 1);
}
