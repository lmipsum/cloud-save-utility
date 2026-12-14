// SPDX-License-Identifier: GPL-3.0-or-later
#include "kept_notice.h"

#include <stddef.h>

#include "delete_page.h"
#include "csu_plugin_paths.h"
#include "dialog_open_file.h"
#include "menu_finish.h"
#include "menu_text.h"
#include "paf.h"
#include "question_dialog.h"

/** The save menu's own text: the app's words without the save's name. */
static const menu_label kKeptSave = {"msg_csu_kept_save", 0};

/**
 * The id of the timer on the delete page that closes the pages once the notice is gone: next below
 * the flow's own timer ids (batch_flow.h), so that the save menu's timers never share one.
 */
#define CLOSE_TIMER 0x7d

const unsigned short *kept_notice_text(void)
{
    return menu_text(&kKeptSave);
}

/** paf's timer on the delete page, once the notice is deleted: the pages close. */
static void on_close_due(void *page, void *untraced, void *untraced_too, void *data)
{
    (void)page;
    (void)untraced;
    (void)untraced_too;
    (void)data;
    const int view = View_Find(CSU_MENU_VIEW);
    if (view != 0)
    {
        menu_close_pages(view, MENU_PAGES_QUESTION, MENU_END_CLOSE);
    }
}

/**
 * The notice is deleted, in paf's job: the pages close from a timer of the delete page, as the
 * notice's own page must not be closed while the notice is being deleted from it.
 */
static void on_notice_gone(void *data)
{
    (void)data;
    question_dialog_answered();
    const int view = View_Find(CSU_MENU_VIEW);
    void *page = view != 0 ? View_FindWidget(view, CSU_DELETE_PAGE) : NULL;
    if (page != NULL)
    {
        PhHandler_SetTimerCB(page, CLOSE_TIMER, on_close_due, NULL, 0.0f);
    }
}

void kept_notice_open(int view, const delete_page_value *values)
{
    // On the delete page as ps3_savedata_plugin's conflict message is on its page, the page taking
    // O (csu_menu.json's onCancel).
    delete_page_show(view, values);
    if (question_dialog_open_on_page(view, CSU_DELETE_PAGE, kept_notice_text()) == NULL)
    {
        menu_close_pages(view, MENU_PAGES_QUESTION, MENU_END_CLOSE);
    }
}

void kept_notice_back(int view)
{
    // The delete question is on the dialog page above and answers O itself. The notice's handler
    // is set only now: recovery, on the launcher's thread, may close the page under the notice,
    // which deletes it.
    if (View_PageRoot(view, CSU_DIALOG_PAGE) == NULL)
    {
        dialog_open_take_away(on_notice_gone, NULL);
    }
}
