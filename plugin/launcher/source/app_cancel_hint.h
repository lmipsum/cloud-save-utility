// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * O's "Cancel" on the app's copy and delete bars, as the Saved Data Utility shows it on its delete
 * in progress: the system's message dialog, which the app's bar is, only ever shows "Back".
 */

#ifndef CSU_APP_CANCEL_HINT_H
#define CSU_APP_CANCEL_HINT_H

#include "launcher_state.h"

/**
 * From the launcher's thread, in a round whose look at the folder found CSU_CANCEL_HINT_REQUEST:
 * once the message dialog is open, arms a one-shot timer on its page, which gives the hint in
 * paf's job unless the request or the dialog is gone by then. Until the dialog is open, the
 * request waits for the next round.
 * @param state the launcher's state, which counts the timer's calls
 */
void app_cancel_hint_round(launcher_state *state);

/**
 * In paf's job, where the timer would run: stops a timer app_cancel_hint_round armed, unless it
 * ran.
 */
void app_cancel_hint_stop(void);

/**
 * From the launcher's thread, as it tears down: whether no timer app_cancel_hint_round armed is
 * left on the dialog, nor in a call. The timer is due within a frame of its arming, and goes with
 * the dialog.
 * @param state the launcher's state, which counts the timer's calls
 * @return 1 when no timer is armed and none is in a call; else 0
 */
int app_cancel_hint_idle(launcher_state *state);

#endif
