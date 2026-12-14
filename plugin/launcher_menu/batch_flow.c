// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_flow.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "batch_ended.h"
#include "button_hints.h"
#include "csu_plugin_paths.h"
#include "heap_address_file.h"
#include "paf.h"
#include "paf_surface.h"
#include "select_row_info.h"
#include "vsh_types.h"
#include "vshcommon.h"
#include "widget_look.h"
#include "xmb_category.h"
#include "xmb_list.h"

/**
 * @name The XMB list's fade
 * ps3_savedata_plugin (ELF 0x5120; firmware not recorded) fades the XMB's list out behind its pages
 * with PhXmList::SetItemAlpha (alpha, milliseconds, delay), and puts it back at once.
 * @{
 */
#define XMB_LIST_HIDDEN 0.0f
#define XMB_LIST_SHOWN 1.0f
#define XMB_LIST_FADE_MILLISECONDS 200.0f
/** @} */

/**
 * The flow a file names (heap_address_file.h); NULL when the file is not there or not as written.
 */
static batch_flow *read_flow(const char *path)
{
    return (batch_flow *)heap_address_file_read(path, sizeof(batch_flow));
}

/** Frees an ended flow with its saves and its row texts (batch_ended_free). */
static void free_flow(void *object)
{
    batch_flow *flow = (batch_flow *)object;
    select_row_texts_free(&flow->row_texts);
    if (flow->chosen.saves != NULL)
    {
        save_batch_free(flow->chosen.saves);
    }
    save_batch_free(flow->saves);
    vsh_delete(flow);
}

/**
 * The XMB's list the flow faded out; NULL when there is none, or when it is gone meanwhile, as
 * when the XMB closed its folder.
 */
static void *faded_xmb_list(const batch_flow *flow)
{
    return flow->xmb_list != NULL ? xmb_list_if_open((uint32_t)(uintptr_t)flow->xmb_list) : NULL;
}

void batch_flow_hide_xmb_list(const batch_flow *flow)
{
    void *list = faded_xmb_list(flow);
    if (list != NULL)
    {
        PhXmList_SetItemAlpha(list, XMB_LIST_HIDDEN, XMB_LIST_FADE_MILLISECONDS, 0.0f);
    }
}

void batch_flow_show_focused_xmb_item(const batch_flow *flow)
{
    void *list = faded_xmb_list(flow);
    void *item = list != NULL ? xmb_list_item(list, xmb_list_focused_index(list)) : NULL;
    if (item != NULL)
    {
        widget_fade_over(item, XMB_LIST_SHOWN, 0.0f);
    }
}

batch_flow *batch_flow_open(void)
{
    return read_flow(CSU_BATCH_OPEN);
}

void batch_flow_take_down(batch_flow *flow)
{
    // No timer of the flow may come after it is freed.
    void *list_page = View_FindWidget(flow->view, CSU_LIST_PAGE);
    if (list_page != NULL)
    {
        PhHandler_KillTimerCB(list_page, BATCH_TICK_TIMER);
        PhHandler_KillTimerCB(list_page, BATCH_FINISH_TIMER);
    }
    // An answered dialog still fading calls no handler of the menu once it is deleted, and lays
    // nothing out.
    if (flow->question.answered != NULL)
    {
        MessageDialog_SetDeleteHandler(flow->question.answered, NULL, NULL);
        flow->question.answered = NULL;
    }
    flow->overwrite.dialog = NULL;
    flow->question.waiting = 0;
    select_row_info_close(flow);
    if (flow->dialog != NULL)
    {
        flow->dialog_ready = 0;
        list_dialog_close(flow->dialog);
        flow->dialog = NULL;
    }
    if (flow->message != NULL)
    {
        MessageDialog_HideDelete(flow->message);
        flow->message = NULL;
    }
    if (flow->frame != NULL)
    {
        MessageDialog_HideDelete(flow->frame);
        flow->frame = NULL;
    }
    // The thumbnail lets go of its icon; it goes with its page, before its pool is freed.
    if (flow->thumbnail != NULL)
    {
        widget_set_texture(flow->thumbnail, NULL, BATCH_THUMBNAIL_ICON_SLOT);
        flow->thumbnail = NULL;
    }
    button_hints_hide();
    xmb_category_refocus();
    void *list = faded_xmb_list(flow);
    if (list != NULL)
    {
        PhXmList_SetItemAlpha(list, XMB_LIST_SHOWN, 0.0f, 0.0f);
    }
    flow->xmb_list = NULL;
}

void batch_flow_release(batch_flow *flow)
{
    surface_pool_free(&flow->thumbnail_pool);
}

batch_flow *batch_flow_live(void *data)
{
    batch_flow *flow = (batch_flow *)data;
    return flow != NULL && !flow->ended ? flow : NULL;
}

void batch_flow_end(batch_flow *flow)
{
    flow->ended = 1;
    // A file of its own, so that a flow that ends before the launcher freed the last one is freed
    // too. Not handed over, it is lost rather than left to seem open.
    batch_ended_hand_over(flow);
    cellFsUnlink(CSU_BATCH_OPEN);
}

void batch_flow_free_ended(void)
{
    batch_ended_round(sizeof(batch_flow), free_flow);
}

void batch_flow_free_listed(const batch_ended_listing *listing)
{
    batch_ended_round_listed(listing, sizeof(batch_flow), free_flow);
}

void batch_flow_forget(void)
{
    cellFsUnlink(CSU_BATCH_OPEN);
    batch_ended_forget();
}
