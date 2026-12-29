// SPDX-License-Identifier: GPL-3.0-or-later
#include "round_files.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stdint.h>

#include "csu_paths.h"

void round_files_read(round_files *files)
{
    round_files_clear(files);
    int directory;
    if (cellFsOpendir(CSU_TMP_ROOT, &directory) != 0)
    {
        return;
    }
    // The names alone, entry by entry: the round needs no file's size, which a read of the
    // entries with their attributes would look up for each.
    CellFsDirent entry;
    uint64_t read = 0;
    while (cellFsReaddir(directory, &entry, &read) == 0 && read > 0)
    {
        round_files_note(files, entry.d_name);
    }
    cellFsClosedir(directory);
}
