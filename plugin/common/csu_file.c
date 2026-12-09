// SPDX-License-Identifier: GPL-3.0-or-later
#include "csu_file.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "csu_text.h"

int64_t csu_read_file(const char *path, char *buffer, uint64_t room)
{
    int file;
    if (room == 0 || cellFsOpen(path, CELL_FS_O_RDONLY, &file, NULL, 0) != 0)
    {
        return -1;
    }
    uint64_t read = 0;
    const int result = cellFsRead(file, buffer, room - 1, &read);
    cellFsClose(file);
    if (result != 0)
    {
        return -1;
    }
    buffer[read] = '\0';
    return (int64_t)read;
}

/** Writes all of a text to an open file. */
static int write_all(int file, const char *text, size_t length)
{
    uint64_t written = 0;
    return cellFsWrite(file, text, length, &written) == 0 && written == length;
}

int csu_write_file(const char *path, const char *text)
{
    int file;
    if (cellFsOpen(path, CELL_FS_O_WRONLY | CELL_FS_O_CREAT | CELL_FS_O_TRUNC, &file, NULL, 0) != 0)
    {
        return 0;
    }
    const int written = write_all(file, text, csu_text_length(text));
    cellFsClose(file);
    return written;
}

int csu_append_line(const char *path, const char *text)
{
    int file;
    if (cellFsOpen(path, CELL_FS_O_WRONLY | CELL_FS_O_CREAT | CELL_FS_O_APPEND, &file, NULL, 0) !=
        0)
    {
        return 0;
    }
    const int written = write_all(file, text, csu_text_length(text)) && write_all(file, "\n", 1);
    cellFsClose(file);
    return written;
}

int csu_file_exists(const char *path)
{
    CellFsStat status;
    return cellFsStat(path, &status) == 0;
}

int csu_remove_file(const char *path)
{
    return cellFsUnlink(path) == 0 || !csu_file_exists(path);
}
