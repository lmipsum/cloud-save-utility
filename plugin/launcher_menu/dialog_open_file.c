// SPDX-License-Identifier: GPL-3.0-or-later
#include "dialog_open_file.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "heap_address_file.h"
#include "vshcommon.h"

/** What is known of a vsh::MessageDialog's size: its vtable word. */
#define MESSAGE_DIALOG_BYTES 4

void dialog_open_keep(const void *dialog)
{
    if (!heap_address_file_write(CSU_DIALOG_OPEN, dialog))
    {
        csu_log("dialog not kept");
    }
}

void dialog_open_forget(void)
{
    cellFsUnlink(CSU_DIALOG_OPEN);
}

/** Fades a dialog out, its delete handler set first: the one it had is replaced, also by none. */
static void hide_delete(void *dialog, void (*on_gone)(void *data), void *data)
{
    MessageDialog_SetDeleteHandler(dialog, on_gone, data);
    MessageDialog_HideDelete(dialog);
    csu_log_value("dialog taken away", (uint32_t)(uintptr_t)dialog);
}

void dialog_open_take_away(void (*on_gone)(void *data), void *data)
{
    void *dialog = heap_address_file_read(CSU_DIALOG_OPEN, MESSAGE_DIALOG_BYTES);
    if (dialog != NULL)
    {
        hide_delete(dialog, on_gone, data);
    }
}

void dialog_open_drop(void)
{
    void *dialog = heap_address_file_read(CSU_DIALOG_OPEN, MESSAGE_DIALOG_BYTES);
    dialog_open_forget();
    if (dialog != NULL)
    {
        hide_delete(dialog, NULL, NULL);
    }
}
