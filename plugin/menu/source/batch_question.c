// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_question.h"

#include <stddef.h>
#include <stdint.h>

#include "list_dialog.h"
#include "csu_log.h"
#include "overwrite_dialog.h"
#include "pad.h"
#include "paf.h"
#include "csu_plugin_paths.h"
#include "select_page.h"
#include "vshcommon.h"
#include "utf8.h"
#include "widget_look.h"
#include "widget_tree.h"

/**
 * The ticks a flow waits for its answered dialog's deletion before it ends without it: 3 s at the
 * tick's 100 ms (batch_tick.c), far longer than the dialog's fade.
 */
#define FINISH_WAIT_TICKS 30

/** Takes the flow's pages away, ends it, and ends the menu. */
static void finish_now(batch_flow *flow, enum menu_end end)
{
    const int view = flow->view;
    select_page_end_query(flow);
    batch_flow_take_down(flow);
    menu_close_pages(view, MENU_PAGES_BATCH, end);
    batch_flow_release(flow);
    // The launcher frees the flow from here on.
    batch_flow_end(flow);
}

/** Ends a flow that waited for its answered dialog's deletion, as it was asked to end. */
static void finish_waited(batch_flow *flow)
{
    flow->finish.waiting = 0;
    finish_now(flow, (enum menu_end)flow->finish.end);
}

/** The answered dialog is deleted: the flow ends as it was asked to, outside the deletion. */
static void on_finish_due(void *page, void *untraced, void *untraced_too, void *data)
{
    (void)page;
    (void)untraced;
    (void)untraced_too;
    batch_flow *flow = batch_flow_live(data);
    if (flow != NULL && flow->finish.waiting)
    {
        finish_waited(flow);
    }
}

/**
 * The answered question's dialog is deleted, its widgets gone with their callbacks into the menu
 * and their textures: a flow waiting to end ends now, from a timer of its list page, outside the
 * deletion of the dialog, whose page the end closes. Without the list page the flow's tick is gone
 * too, so it ends at once.
 */
static void on_answered_deleted(void *dialog)
{
    batch_flow *flow = batch_flow_open();
    if (flow == NULL || flow->question.answered != dialog)
    {
        return;
    }
    flow->question.answered = NULL;
    if (flow->overwrite.dialog == dialog)
    {
        flow->overwrite.dialog = NULL;
    }
    if (!flow->finish.waiting)
    {
        return;
    }
    void *page = View_FindWidget(flow->view, CSU_LIST_PAGE);
    if (page == NULL)
    {
        finish_waited(flow);
        return;
    }
    PhHandler_SetTimerCB(page, BATCH_FINISH_TIMER, on_finish_due, flow, 0.0f);
}

void batch_question_finish(batch_flow *flow, enum menu_end end)
{
    if (flow->finish.waiting)
    {
        return;
    }
    if (flow->question.answered == NULL)
    {
        finish_now(flow, end);
        return;
    }
    flow->finish.waiting = 1;
    flow->finish.ticks = 0;
    flow->finish.end = (uint8_t)end;
}

/**
 * The widgets on the page of the last question's dialog: the list page's for a notice there, else
 * the dialog page's; 0 without the page.
 */
static int32_t dialog_page_widgets(const batch_flow *flow)
{
    void *page =
        View_FindWidget(flow->view, flow->question.page_notice ? CSU_LIST_PAGE : CSU_DIALOG_PAGE);
    return page != NULL ? widget_child_count(page) : 0;
}

/**
 * Whether the last question's dialog is gone: a dialog that answered goes by itself after its
 * answer's handler, fading out, and the input comes back to its page then. The dialog page keeps a
 * widget of its own, and the list page its thumbnail, made before the first notice on it and only
 * hidden after: the dialog is gone once its page has fewer widgets than while it was there. A
 * notice on the list page is gone too once its deletion is told.
 */
static int dialog_gone(const batch_flow *flow)
{
    return (flow->question.page_notice && flow->question.answered == NULL) ||
           dialog_page_widgets(flow) < flow->question.page_widgets;
}

/**
 * Opens a notice on the list page, beside the save the page shows, as ps3_savedata_plugin opens its
 * conflict page's message on that page: the page has the input, and its O answers the notice
 * (batch_question_back).
 */
static void *open_page_notice(const batch_flow *flow)
{
    View_Activate(flow->view);
    View_PageActivateByName(flow->view, CSU_LIST_PAGE);
    return question_dialog_open_on_page(flow->view, CSU_LIST_PAGE, flow->question.text);
}

/**
 * Opens the waiting question over the pages; the flow ends when its dialog does not open.
 * @return 0 when the flow ended
 */
static int open_question(batch_flow *flow)
{
    batch_question *question = &flow->question;
    question->waiting = 0;
    const enum question_kind kind = (enum question_kind)question->kind;
    if (kind == QUESTION_OVERWRITE)
    {
        // Numbered before it opens: its layout may come before the open returns.
        ++flow->overwrite.number;
        flow->overwrite.laid_out = 0;
    }
    // The overwrite question has room for its contents, which its layout puts there.
    void *dialog = NULL;
    if (kind == QUESTION_OVERWRITE)
    {
        dialog = question_dialog_open_with_room(flow->view, question->text, kind, question->answer,
                                                overwrite_dialog_room(), overwrite_dialog_on_room,
                                                (void *)(uintptr_t)flow->overwrite.number);
    }
    else if (kind == QUESTION_PAGE_NOTICE)
    {
        dialog = open_page_notice(flow);
    }
    else
    {
        dialog = question_dialog_open(flow->view, question->text, kind, question->answer);
    }
    if (dialog == NULL)
    {
        batch_question_finish(flow, MENU_END_CLOSE);
        return 0;
    }
    question->open = dialog;
    if (kind == QUESTION_OVERWRITE)
    {
        flow->overwrite.dialog = dialog;
    }
    // The question has the input now: a page shown again under the last answer's fading dialog
    // takes it back only after the next answer.
    question->refocus_page = NULL;
    question->refocus_widget = NULL;
    question->refocus_list_dialog = 0;
    question->page_notice = kind == QUESTION_PAGE_NOTICE;
    question->page_widgets = dialog_page_widgets(flow);
    return 1;
}

/**
 * Opens the flow's waiting question once X and O are up.
 * @return 0 when its dialog did not open and the flow ended
 */
static int open_waiting(batch_flow *flow)
{
    if (flow->question.waiting && !pad_answer_down(&flow->pad))
    {
        return open_question(flow);
    }
    return 1;
}

void batch_question_ask_text(batch_flow *flow, const unsigned short *text, enum question_kind kind,
                             question_answer on_answer)
{
    flow->step = BATCH_STEP_QUESTION;
    if (text == NULL)
    {
        batch_question_finish(flow, MENU_END_CLOSE);
        return;
    }
    batch_question *question = &flow->question;
    utf16_copy(question->text, BATCH_QUESTION_UNITS, text);
    question->kind = (uint8_t)kind;
    question->answer = on_answer;
    question->waiting = 1;
    open_waiting(flow);
}

void batch_question_ask(batch_flow *flow, const menu_label *text, enum question_kind kind,
                        question_answer on_answer)
{
    batch_question_ask_text(flow, menu_text(text), kind, on_answer);
}

batch_flow *batch_question_take_answer(void)
{
    question_dialog_answered();
    batch_flow *flow = batch_flow_open();
    if (flow == NULL)
    {
        csu_log("no batch for the answer");
        return NULL;
    }
    batch_question *question = &flow->question;
    // An earlier answered dialog still fading is not told of again: only the latest ends the flow.
    if (question->answered != NULL)
    {
        MessageDialog_SetDeleteHandler(question->answered, NULL, NULL);
    }
    question->answered = question->open;
    question->open = NULL;
    if (question->answered != NULL)
    {
        MessageDialog_SetDeleteHandler(question->answered, on_answered_deleted, question->answered);
    }
    return flow;
}

void batch_question_refocus_page(batch_flow *flow, const char *page, void *widget)
{
    flow->question.refocus_page = page;
    flow->question.refocus_widget = widget;
}

void batch_question_back(batch_flow *flow)
{
    batch_question *question = &flow->question;
    if (question->open == NULL || !question->page_notice)
    {
        return;
    }
    // In a dialog's own order: the answer first, which notes the dialog until it is deleted, then
    // the fade-out.
    void *dialog = question->open;
    question->answer(QUESTION_BACK, NULL);
    MessageDialog_HideDelete(dialog);
}

void batch_question_refocus_list_dialog(batch_flow *flow)
{
    flow->question.refocus_list_dialog = 1;
}

/** Gives the waiting page and widget, or the list dialog, the input once the dialog is gone. */
static void refocus(batch_flow *flow)
{
    batch_question *question = &flow->question;
    if ((!question->refocus_list_dialog && question->refocus_page == NULL) || !dialog_gone(flow))
    {
        return;
    }
    if (question->refocus_list_dialog)
    {
        list_dialog_refocus();
        question->refocus_list_dialog = 0;
    }
    if (question->refocus_page == NULL)
    {
        return;
    }
    View_Activate(flow->view);
    View_PageActivateByName(flow->view, question->refocus_page);
    if (question->refocus_widget != NULL)
    {
        PhWidget_SetFocus(question->refocus_widget, NULL, WIDGET_FOCUS_MODE);
    }
    question->refocus_page = NULL;
    question->refocus_widget = NULL;
}

int batch_question_tick(batch_flow *flow)
{
    // A flow waiting to end leaves its pages as they are until it ends; should the dialog's
    // deletion never be told, it ends anyway.
    if (flow->finish.waiting)
    {
        if (++flow->finish.ticks >= FINISH_WAIT_TICKS)
        {
            csu_log("answered dialog's deletion not told");
            // A dialog still on its page keeps its delete handler until the flow is taken down,
            // which takes the handler away, as the handler's code goes with the menu; one gone
            // from its page is deleted, and its pointer is not used again.
            if (dialog_gone(flow))
            {
                flow->question.answered = NULL;
            }
            finish_waited(flow);
        }
        return 0;
    }
    if (!open_waiting(flow))
    {
        return 0;
    }
    refocus(flow);
    return 1;
}
