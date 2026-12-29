// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The Saved Data Utility sets O's word itself, from the VSH, after it opens its "Deleting..."
 * dialog (ps3_savedata_plugin 0x1fda4: system_plugin's msg_cancel). The system's message dialog
 * keeps the word O had as it opens, sets "Back", and sets the kept word again as it closes
 * (msgdialog_plugin in basic_plugins.sprx, 0xd240 and 0xd03c); its page is open from after the
 * first until the second. So "Cancel" is set only while that page is open, and goes with the
 * dialog. The addresses are ELF addresses of the modules; the firmware version they were traced
 * on is not recorded.
 * The launcher's thread only finds the dialog's page and asks for a one-shot timer on it; the hint
 * is set in the timer's callback, in paf's job, where the dialog sets and restores the word too,
 * once the request and the page are found still there. The timer goes with the page. Only arming
 * it is left to the launcher's thread: while the app runs, the save menu's view, whose code runs in
 * paf's job, is not loaded, and nothing else of the plugins' is there to arm it from.
 */
#include "app_cancel_hint.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "button_hints.h"
#include "launcher_state.h"
#include "csu_plugin_paths.h"
#include "paf.h"

#define DIALOG_VIEW "msgdialog_plugin"
#define DIALOG_PAGE "page_msgdialog"
/** The id of the hint's timer on the dialog's page. */
#define APP_CANCEL_HINT_TIMER 0x7d
/** A frame: the callback comes in paf's job's next round. */
#define APP_CANCEL_HINT_DELAY_MILLISECONDS 16.666f

/** The message dialog's page while it is open; NULL otherwise. */
static void *dialog_page(void)
{
    const int view = View_Find(DIALOG_VIEW);
    return view != 0 ? View_FindWidget(view, DIALOG_PAGE) : NULL;
}

/** In paf's job: the hint, if the app still asks for it and the dialog is still open. */
static void on_cancel_hint_due(void *page, void *untraced, void *untraced_too, void *data)
{
    (void)untraced;
    (void)untraced_too;
    // The call counts itself from its body's first step to its last, so that the teardown's
    // TEARDOWN_TIMERS and TEARDOWN_HANDLERS steps wait for it. A call whose timer paf already
    // took away is caught by the handlers' step once the call has counted itself; a call that
    // counts itself later still is covered only by the grace after the teardown, as every
    // epilogue is.
    launcher_state *state = (launcher_state *)data;
    launcher_state_hint_call_begins(state);
    CellFsStat status;
    if (cellFsStat(CSU_CANCEL_HINT_REQUEST, &status) == 0 && dialog_page() == page)
    {
        cellFsUnlink(CSU_CANCEL_HINT_REQUEST);
        button_hints_show_back_only(BACK_HINT_CANCEL);
    }
    launcher_state_hint_call_ends(state);
}

void app_cancel_hint_round(launcher_state *state)
{
    void *page = dialog_page();
    if (page != NULL)
    {
        PhHandler_SetTimerCB(page, APP_CANCEL_HINT_TIMER, on_cancel_hint_due, state,
                             APP_CANCEL_HINT_DELAY_MILLISECONDS);
    }
}

void app_cancel_hint_stop(void)
{
    void *page = dialog_page();
    if (page != NULL)
    {
        PhHandler_KillTimerCB(page, APP_CANCEL_HINT_TIMER);
    }
}

int app_cancel_hint_idle(launcher_state *state)
{
    void *page = dialog_page();
    const int armed = page != NULL && PhHandler_IsTimerCB(page, APP_CANCEL_HINT_TIMER);
    return !armed && launcher_state_hint_calls(state) == 0;
}
