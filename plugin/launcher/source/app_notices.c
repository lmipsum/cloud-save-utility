// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_notices.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "csu_paths.h"
#include "sys_prx_for_user.h"
#include "utf8.h"
#include "vshtask.h"

/**
 * The longest notification, its closing NUL counted, that the launcher hands the system:
 * webMAN MOD never hands it more (show_msg()'s msg[240] in include/notify/vsh_notify.h,
 * https://github.com/aldostools/webMAN-MOD); the XMB froze after one of about 480 bytes.
 */
#define NOTIFICATION_BYTES 240

/** Shows one of the app's lines as a notification, cut to what the system takes. */
static void notify(const char *line, size_t size)
{
    char text[NOTIFICATION_BYTES];
    const size_t length = utf8_fit(line, size, sizeof text);
    _sys_memcpy(text, line, length);
    text[length] = '\0';
    if (length > 0)
    {
        vshtask_notify(0, text);
    }
}

void app_notices_take(char *notices, uint64_t *size)
{
    int file;
    if (cellFsOpen(CSU_NOTIFY_REQUEST, CELL_FS_O_RDONLY, &file, NULL, 0) != 0)
    {
        return;
    }
    uint64_t read = 0;
    cellFsRead(file, notices + *size, APP_NOTICES_BYTES - *size, &read);
    cellFsClose(file);
    cellFsUnlink(CSU_NOTIFY_REQUEST);
    *size += read;
}

void app_notices_show(const char *notices, uint64_t size)
{
    size_t start = 0;
    for (size_t i = 0; i <= size; ++i)
    {
        if (i == size || notices[i] == '\n')
        {
            notify(notices + start, i - start);
            start = i + 1;
        }
    }
}
