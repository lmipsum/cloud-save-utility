// SPDX-License-Identifier: GPL-3.0-or-later
// paf (4.82/4.88 vsh.self): View::Activate makes a view the active one and gives the focus to its
// active page node (+0x180); PageActivate(node) sets that node and focuses the page's widget.
// Neither focuses the XMB's list inside the page, which explore_plugin does itself; its own
// Menu::open saves and restores the active page node the same way.
//
// The list's other rows' labels go as the input goes, but they stay when explore_plugin is still
// fading them in after opening a folder (measured). So their alpha is set as the input goes,
// which wins over that fade, and set back as the input returns, as explore_plugin's own focus code
// does (PhXmList::SetOtherLabelAlpha(1, 300 ms) at its 0x17eabc); the list's focus in does not.
// A list that showed no other labels gets none back: fading them in there, for the launcher to
// hide them again a tick later, made them flash.
#include "xmb_state.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "explore_menu_look.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_file.h"
#include "csu_text.h"
#include "paf.h"
#include "vtable.h"
#include "widget_look.h"
#include "xmb_list.h"
#include "vsh_plugins.h"

// PhWidget::SetFocus's mode, as explore_plugin focuses its lists.
// The other rows' label alpha while the input is away, and back; with explore_plugin's times for
// its menu's open (0x4a254) and its focus code's labels.
#define OTHER_LABELS_HIDDEN 0.0f
#define OTHER_LABELS_SHOWN 1.0f
#define OTHER_LABELS_HIDE_MILLISECONDS 200.0f
#define OTHER_LABELS_SHOW_MILLISECONDS 300.0f
#define VIEW_ACTIVE_PAGE 0x180
// The file's words, each as hex and a space: explore_plugin's view, its active page node, its
// focused list, whether that kept its other rows' labels hidden.
#define STATE_WORDS 4
#define STATE_BYTES (STATE_WORDS * (CSU_HEX_DIGITS + 1))

/** What xmb_state_save saved; zero where nothing was. */
typedef struct
{
    uint32_t view;
    uint32_t page;
    uint32_t list;
    uint32_t other_labels_hidden;
} xmb_state;

/** Takes the saved state, which is used up; all zero when there is none. */
static xmb_state take_state(void)
{
    xmb_state state = {0, 0, 0, 0};
    char text[STATE_BYTES + 1];
    const int64_t read = csu_read_file(CSU_XMB_STATE, text, sizeof text);
    cellFsUnlink(CSU_XMB_STATE);
    if (read < STATE_BYTES - 1)
    {
        return state;
    }
    int valid = 1;
    state.view = csu_text_get_hex(text, &valid);
    state.page = csu_text_get_hex(text + CSU_HEX_DIGITS + 1, &valid);
    state.list = csu_text_get_hex(text + 2 * (CSU_HEX_DIGITS + 1), &valid);
    state.other_labels_hidden = csu_text_get_hex(text + 3 * (CSU_HEX_DIGITS + 1), &valid);
    if (!valid)
    {
        state.view = state.page = state.list = state.other_labels_hidden = 0;
    }
    return state;
}

void xmb_state_save(int other_labels_hidden)
{
    const int explore = View_Find(VSH_EXPLORE_PLUGIN);
    if (explore == 0)
    {
        cellFsUnlink(CSU_XMB_STATE);
        return;
    }
    void *list = xmb_focused_list();
    if (list != NULL)
    {
        PhXmList_SetOtherLabelAlpha(list, OTHER_LABELS_HIDDEN, OTHER_LABELS_HIDE_MILLISECONDS,
                                    0.0f);
    }
    const uint32_t words[STATE_WORDS] = {
        (uint32_t)explore,
        object_word((const void *)(uintptr_t)explore, VIEW_ACTIVE_PAGE),
        (uint32_t)(uintptr_t)list,
        (uint32_t)(other_labels_hidden != XMB_STATE_LABELS_SHOWN),
    };
    char text[STATE_BYTES + 1];
    size_t length = 0;
    for (int i = 0; i < STATE_WORDS; ++i)
    {
        length = csu_text_put_hex(text, length, words[i]);
        text[length++] = ' ';
    }
    text[length - 1] = '\0';
    if (!csu_write_file(CSU_XMB_STATE, text))
    {
        csu_log("XMB state not saved");
        cellFsUnlink(CSU_XMB_STATE);
    }
}

/** The saved list, if it is still one of explore_plugin's lists; a gone list is not touched. */
static void *current_list(uint32_t saved)
{
    void *list = xmb_list_if_open(saved);
    if (list == NULL)
    {
        csu_log_value("saved list gone", saved);
    }
    return list;
}

void xmb_state_restore(void)
{
    explore_menu_look_hide();
    const xmb_state state = take_state();
    const int explore = View_Find(VSH_EXPLORE_PLUGIN);
    if (explore != 0)
    {
        View_Activate(explore);
        // The page node is only trusted from the same explore_plugin it was saved from.
        if (state.page != 0 && state.view == (uint32_t)explore)
        {
            View_PageActivatePage(explore, (void *)(uintptr_t)state.page);
        }
        else
        {
            View_PageActivateByName(explore, XMB_LIST_PAGE);
        }
        void *list = state.list != 0 ? current_list(state.list) : xmb_focused_list();
        if (list != NULL)
        {
            PhWidget_SetFocus(list, NULL, WIDGET_FOCUS_MODE);
            if (!state.other_labels_hidden)
            {
                PhXmList_SetOtherLabelAlpha(list, OTHER_LABELS_SHOWN,
                                            OTHER_LABELS_SHOW_MILLISECONDS, 0.0f);
            }
            else
            {
                PhXmList_SetOtherLabelAlpha(list, OTHER_LABELS_HIDDEN, 0.0f, 0.0f);
            }
        }
        return;
    }
    const int xmb = View_Find(VSH_XMB_PLUGIN);
    if (xmb != 0)
    {
        View_Activate(xmb);
        View_PageActivateByName(xmb, VSH_XMB_PAGE);
    }
}
