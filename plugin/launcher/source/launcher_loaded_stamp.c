// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher_loaded_stamp.h"

#include <cell/fs/cell_fs_file_api.h>

#include "csu_file.h"
#include "csu_paths.h"

void launcher_loaded_stamp_text(uint64_t size, int64_t modified, char *text)
{
    size_t length = csu_text_put_hex(text, 0, (uint32_t)size);
    text[length++] = ' ';
    length = csu_text_put_hex(text, length, (uint32_t)modified);
    text[length] = '\0';
}

int launcher_loaded_stamp_note(void)
{
    CellFsStat status;
    if (cellFsStat(CSU_LAUNCHER_BUNDLED, &status) != 0)
    {
        return 0;
    }
    char text[LAUNCHER_LOADED_STAMP_BYTES];
    launcher_loaded_stamp_text(status.st_size, status.st_mtime, text);
    return csu_write_file(CSU_LAUNCHER_LOADED, text);
}
