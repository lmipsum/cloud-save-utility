// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * vsh::MessageDialog as ps3_savedata_plugin (4.82/4.88, ELF addresses) opens it on its empty
 * page_dialog_fg: for the delete questions (0x1f5c8) with type 0, 5, buttons 1; for the question
 * before a copy is cancelled (0xb6bc) with type 0, 0, buttons 1; for a message (0x1f5f8) with type
 * 2, 7, no buttons, after it has hidden X's hint and shown O's; for the question whether to copy
 * the saved data (0xb44c, msg_savedata_copy_ask2) with type 0, icon 2, buttons 1; for the question
 * whether to overwrite, on a page of the same priority (page_plugin_dialog_ow, 0x15aa8), with type
 * 0xa, no icon, buttons 1, in its own dialog that has room for its widgets (overwrite_dialog.c);
 * always 0x64 last. vsh::MessageDialog's type 0xa leaves O unanswered (measured on RPCS3), where
 * the system's question answers O as No (0x18bdc); its type 0, the same to look at, answers it. The
 * dialog answers through its callback, 0 for Yes, and goes by itself; ps3_savedata_plugin only
 * forgets it then.
 */
#include "question_dialog.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "button_hints.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "heap_address_file.h"
#include "paf.h"
#include "sys_prx_for_user.h"
#include "utf8.h"
#include "vsh_types.h"
#include "vshcommon.h"

/** vsh::MessageDialog's last argument, as ps3_savedata_plugin passes it; meaning not traced. */
#define DIALOG_LAST 0x64
/** The most units of a dialog's text; more are left out. */
#define TEXT_UNITS 192

/** vsh::MessageDialog's arguments for a kind of dialog. */
typedef struct
{
    int type;
    int icon;
    int buttons;
} dialog_style;

/**
 * The arguments ps3_savedata_plugin opens a kind of dialog with. The overwrite question takes
 * type 0, not the system's 0xa, as vsh::MessageDialog's 0xa leaves O unanswered.
 */
static dialog_style style_of(enum question_kind kind)
{
    switch (kind)
    {
    case QUESTION_CANCEL:
        return (dialog_style){0, 0, 1};
    case QUESTION_COPY:
        return (dialog_style){0, 2, 1};
    case QUESTION_NOTICE:
        return (dialog_style){2, 7, 0};
    case QUESTION_OVERWRITE:
        return (dialog_style){0, 0, 1};
    case QUESTION_DELETE:
    default:
        return (dialog_style){0, 5, 1};
    }
}

/** Keeps the open dialog for recovery, which can take it away. */
static void keep_dialog(const void *dialog)
{
    if (!heap_address_file_write(CSU_DIALOG_OPEN, dialog))
    {
        csu_log("dialog not kept");
    }
}

vsh_wstring question_dialog_text(unsigned short *units)
{
    uint32_t length = 0;
    while (units[length] != 0)
    {
        ++length;
    }
    vsh_wstring string = {0, {{0}}, length, VSH_WSTRING_IN_PLACE};
    if (length <= VSH_WSTRING_IN_PLACE)
    {
        _sys_memcpy(string.data.text, units, (length + 1) * sizeof *units);
    }
    else
    {
        // The dialog copies the text, so a long one may point at the caller's units as its heap.
        string.data.heap = units;
        string.capacity = length;
    }
    return string;
}

/** Opens a dialog; with a layout, with room under its text, else as MessageDialog_Open. */
static void *open_dialog(int view, const unsigned short *text, enum question_kind kind,
                         question_answer on_answer, float room, question_layout on_layout,
                         void *data)
{
    View_PageOpen(view, CSU_DIALOG_PAGE, 0, 0, CSU_DIALOG_PAGE_PRIORITY, 0, 0);
    View_PageActivateByName(view, CSU_DIALOG_PAGE);
    void *parent = View_FindWidget(view, CSU_DIALOG_PAGE);
    if (parent == NULL || text == NULL)
    {
        return NULL;
    }
    unsigned short units[TEXT_UNITS];
    utf16_copy(units, TEXT_UNITS, text);
    const vsh_wstring string = question_dialog_text(units);
    const dialog_style style = style_of(kind);
    if (kind == QUESTION_NOTICE)
    {
        button_hints_show_back_only(BACK_HINT_BACK);
    }
    void *dialog =
        on_layout != NULL
            ? MessageDialog_OpenAt(parent, &string, style.type, (void *)on_answer, style.icon,
                                   style.buttons, on_layout, room, data, DIALOG_LAST)
            : MessageDialog_Open(parent, &string, style.type, (void *)on_answer, style.icon,
                                 style.buttons, data, DIALOG_LAST);
    if (dialog != NULL)
    {
        keep_dialog(dialog);
    }
    return dialog;
}

void *question_dialog_open(int view, const unsigned short *text, enum question_kind kind,
                           question_answer on_answer)
{
    return open_dialog(view, text, kind, on_answer, 0.0f, NULL, (void *)(uintptr_t)view);
}

void *question_dialog_open_with_room(int view, const unsigned short *text, enum question_kind kind,
                                     question_answer on_answer, float room,
                                     question_layout on_layout, void *data)
{
    return open_dialog(view, text, kind, on_answer, room, on_layout, data);
}

void question_dialog_answered(void)
{
    cellFsUnlink(CSU_DIALOG_OPEN);
}
