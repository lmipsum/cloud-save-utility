// SPDX-License-Identifier: GPL-3.0-or-later
#include "round_files_rule.h"

#include <stddef.h>

#include "csu_plugin_paths.h"
#include "sys_prx_for_user.h"

/** A file's name in CSU_TMP_DIR, from its path there. */
#define TMP_NAME(path) ((path) + sizeof CSU_TMP_DIR - 1)

/**
 * A round file's name; a switch rather than a table, so that -Wswitch names a round_file added
 * without one.
 * @return NULL for ROUND_FILE_COUNT, which is no file
 */
static const char *file_name(enum round_file file)
{
    switch (file)
    {
    case ROUND_FILE_MENU_RELEASE:
        return TMP_NAME(CSU_MENU_RELEASE);
    case ROUND_FILE_LAUNCH:
        return TMP_NAME(CSU_LAUNCH_REQUEST);
    case ROUND_FILE_MENU_REFOCUS:
        return TMP_NAME(CSU_MENU_REFOCUS);
    case ROUND_FILE_CANCEL_HINT:
        return TMP_NAME(CSU_CANCEL_HINT_REQUEST);
    case ROUND_FILE_NOTIFY:
        return TMP_NAME(CSU_NOTIFY_REQUEST);
    case ROUND_FILE_REGISTER:
        return TMP_NAME(CSU_REGISTER_REQUEST);
    case ROUND_FILE_REGISTER_TAKING:
        return TMP_NAME(CSU_REGISTER_TAKING);
    case ROUND_FILE_UNINSTALL:
        return TMP_NAME(CSU_UNINSTALL_REQUEST);
    case ROUND_FILE_COUNT:
        break;
    }
    return NULL;
}

void round_files_clear(round_files *files)
{
    files->present = 0;
    batch_ended_listing_clear(&files->batch);
}

void round_files_note(round_files *files, const char *name)
{
    for (int file = 0; file < ROUND_FILE_COUNT; ++file)
    {
        const char *file_text = file_name((enum round_file)file);
        if (file_text != NULL && _sys_strcmp(name, file_text) == 0)
        {
            files->present |= 1u << file;
            return;
        }
    }
    batch_ended_listing_note(&files->batch, name);
}

int round_files_has(const round_files *files, enum round_file file)
{
    return (files->present >> file) & 1u;
}
