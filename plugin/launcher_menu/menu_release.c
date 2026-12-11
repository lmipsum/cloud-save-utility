// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu_release.h"

#include <cell/fs/cell_fs_file_api.h>

#include "csu_file.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"

/**
 * @name The request's text: what follows the unload
 * @{
 */
#define RELEASE_ONLY "release"
#define RELEASE_SWITCH_LIST "switch"
/** @} */
/** Room for a request's text; a longer one reads as MENU_RELEASE_ONLY. */
#define REQUEST_BYTES 16

void menu_release_request(enum menu_release_then then)
{
    if (!csu_write_file(CSU_MENU_RELEASE,
                        then == MENU_RELEASE_SWITCH_LIST ? RELEASE_SWITCH_LIST : RELEASE_ONLY))
    {
        csu_log("release not requested");
    }
}

int menu_release_take(enum menu_release_then *then)
{
    char request[REQUEST_BYTES];
    const int64_t read = csu_read_file(CSU_MENU_RELEASE, request, sizeof request);
    if (read < 0)
    {
        return 0;
    }
    cellFsUnlink(CSU_MENU_RELEASE);
    const int same = csu_text_equals_n(request, (size_t)read, RELEASE_SWITCH_LIST);
    *then = same ? MENU_RELEASE_SWITCH_LIST : MENU_RELEASE_ONLY;
    return 1;
}
