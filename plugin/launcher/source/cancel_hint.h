// SPDX-License-Identifier: GPL-3.0-or-later
// O's "Cancel" on the app's copy and delete bars, as the Saved Data Utility shows it on its delete
// in progress: the system's message dialog, which the app's bar is, only ever shows "Back".

#ifndef CSU_CANCEL_HINT_H
#define CSU_CANCEL_HINT_H

#include "launcher_state.h"

/**
 * Once the app asked for O's "Cancel" (CSU_CANCEL_HINT_REQUEST) and the message dialog is open,
 * has paf's job give it the hint, unless the ask or the dialog is gone by then; until the dialog
 * is open the ask waits for the next round.
 */
void cancel_hint_round(launcher_state *state);

/**
 * In paf's job, where the timer would run: stops a timer cancel_hint_round armed, unless it ran.
 */
void cancel_hint_stop(void);

/**
 * From the launcher's thread: whether no timer cancel_hint_round armed is left on the dialog, nor
 * in a call. The timer is due within a frame of its arming, and goes with the dialog.
 */
int cancel_hint_idle(launcher_state *state);

#endif
