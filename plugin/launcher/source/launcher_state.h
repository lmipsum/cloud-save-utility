// SPDX-License-Identifier: GPL-3.0-or-later
// What the launcher's code in paf's job shares with its thread, on the VSH's heap: paf's handlers
// the launcher asked for are counted until they ran, as the thread's teardown, for a stop as for
// the app's uninstall (launcher_teardown.h), waits for them before it ends. The thread makes the
// block once the VSH is up, and frees it once torn down; its address is in CSU_LAUNCHER_STATE, as
// paf's handlers have no other way to it: the module writes no global. The module's stop and the
// thread meet through the launcher's event flag (launcher_flag.h).

#ifndef CSU_LAUNCHER_STATE_H
#define CSU_LAUNCHER_STATE_H

#include <stdint.h>

typedef struct
{
    /** LAUNCHER_STATE_MARK, so that no other heap block passes for the state. */
    uint32_t mark;
    /** Set by the thread as its teardown starts: no handler is handed to paf after it, but for
     * the teardown's own (launcher_state_count_handler). */
    volatile uint32_t tearing_down;
    /** paf's handlers handed and not run yet; changed by the thread and by paf's job. */
    volatile uint32_t pending_handlers;
    /** The cancel hint's timer calls under way (cancel_hint.c), in paf's job. */
    volatile uint32_t hint_calls;
    /** Set by the thread as it asks paf to unload the save menu's view; cleared by paf's handler
     * once the view is gone. */
    volatile uint32_t view_unloading;
    /** Set by the thread as it asks paf to load webMAN's proxy as a view; cleared by paf's
     * handler, whether the view loaded or not. */
    volatile uint32_t forward_loading;
} launcher_state;

/** The state as the thread makes it. */
void launcher_state_init(launcher_state *state);

/** Whether a block is a launcher state. */
int launcher_state_valid(const launcher_state *state);

/** Before the block is freed: it is no launcher state any more, should its file be left. */
void launcher_state_forget(launcher_state *state);

/**
 * Counts a paf handler about to be handed out, from whichever thread hands it.
 * @return 0 once the teardown started: the handler must not be handed then, nor is it counted
 */
int launcher_state_hand_handler(launcher_state *state);

/**
 * Counts a paf handler about to be handed out by the thread's own teardown, which waits for it.
 */
void launcher_state_count_handler(launcher_state *state);

/**
 * As a handler's last step: it ran, and returns from the module's code now.
 * @param state NULL when the handler did not find it: the handler stays counted then, and the
 *        teardown waits on, as it cannot tell that the handler ran
 */
void launcher_state_handler_ran(launcher_state *state);

/** paf's handlers handed and not run yet. */
uint32_t launcher_state_pending(launcher_state *state);

/** In paf's job, as a cancel hint call's first step: it runs in the module's code. */
void launcher_state_hint_call_begins(launcher_state *state);

/** In paf's job, as a cancel hint call's last step: it returns from the module's code now. */
void launcher_state_hint_call_ends(launcher_state *state);

/** The cancel hint's calls under way. */
uint32_t launcher_state_hint_calls(launcher_state *state);

/** What the teardown's last step waits for: the handlers not run yet and the calls under way. */
uint32_t launcher_state_busy(launcher_state *state);

/** From the thread: no handler is handed any more. */
void launcher_state_begin_teardown(launcher_state *state);

/** Whether the thread's teardown started (launcher_state_begin_teardown()). */
int launcher_state_tearing_down(const launcher_state *state);

/**
 * Notes that paf unloads the save menu's view: set by the thread as it asks paf to, cleared by
 * paf's handler once the view is gone.
 */
void launcher_state_set_view_unloading(launcher_state *state, int unloading);

/** Whether paf unloads the save menu's view, as launcher_state_set_view_unloading() noted. */
int launcher_state_view_unloading(const launcher_state *state);

/**
 * Notes that paf loads webMAN's proxy as a view: set by the thread as it asks paf to, cleared by
 * paf's handler once the load ended, loaded or not.
 */
void launcher_state_set_forward_loading(launcher_state *state, int loading);

/** Whether paf loads webMAN's proxy, as launcher_state_set_forward_loading() noted. */
int launcher_state_forward_loading(const launcher_state *state);

/**
 * The launcher's state, from CSU_LAUNCHER_STATE; a read that fails is tried again twice.
 * @return NULL when the file is missing or names no state
 */
launcher_state *launcher_state_find(void);

#endif
