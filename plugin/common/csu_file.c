// SPDX-License-Identifier: GPL-3.0-or-later
#include "csu_file.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "csu_text.h"
#include "sys_prx_for_user.h"

/** A folder's path and a name of up to 255 bytes in it. */
#define DIRECTORY_FILE_PATH_BYTES 320
/** The mode lv2 makes a folder with, the one the app makes its own folders with. */
#define DIRECTORY_MODE 0755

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
    const int written = write_all(file, text, _sys_strlen(text));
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
    const int written = write_all(file, text, _sys_strlen(text)) && write_all(file, "\n", 1);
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

/**
 * A folder's path without its slash, as lv2's folder calls take it.
 * @return the path's length; 0 when it does not fit or ends in no slash
 */
static size_t without_slash(const char *directory, char *path, size_t room)
{
    const size_t length = csu_text_append(path, 0, room, directory);
    if (length < 2 || length != _sys_strlen(directory) || path[length - 1] != '/')
    {
        return 0;
    }
    path[length - 1] = '\0';
    return length - 1;
}

int csu_make_directory(const char *directory)
{
    char path[DIRECTORY_FILE_PATH_BYTES];
    if (without_slash(directory, path, sizeof path) == 0)
    {
        return 0;
    }
    cellFsMkdir(path, DIRECTORY_MODE);
    return csu_file_exists(path);
}

/** Whether a name in a folder is the folder itself or the one it is in. */
static int is_dot_entry(const char *name)
{
    return _sys_strcmp(name, ".") == 0 || _sys_strcmp(name, "..") == 0;
}

int csu_remove_directory(const char *directory)
{
    char path[DIRECTORY_FILE_PATH_BYTES];
    const size_t folder = without_slash(directory, path, sizeof path);
    int handle;
    if (folder == 0 || cellFsOpendir(path, &handle) != 0)
    {
        return folder != 0 && !csu_file_exists(path);
    }
    path[folder] = '/';
    CellFsDirent entry;
    uint64_t read = 0;
    while (cellFsReaddir(handle, &entry, &read) == 0 && read > 0)
    {
        const size_t name = _sys_strlen(entry.d_name);
        if (!is_dot_entry(entry.d_name) &&
            csu_text_append(path, folder + 1, sizeof path, entry.d_name) == folder + 1 + name)
        {
            cellFsUnlink(path);
        }
    }
    cellFsClosedir(handle);
    path[folder] = '\0';
    cellFsRmdir(path);
    return !csu_file_exists(path);
}
