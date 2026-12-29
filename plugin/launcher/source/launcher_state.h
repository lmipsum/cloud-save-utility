// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The block on the VSH's heap that the launcher's thread shares with the launcher's code in paf's
 * job. Each paf handler the launcher asks for is counted until it ran, because the thread's
 * teardown (launcher_teardown.h), for module_stop as for the app's uninstall, waits for all of them
 * before the thread ends. The thread makes the block once the VSH is up and frees it once torn
 * down. The block's address is kept in CSU_LAUNCHER_STATE, because paf's handlers have no other way
 * to it: the module writes no global. module_stop and the thread meet through the launcher's event
 * flag instead (launcher_flag.h), as module_stop may run before the block exists.
 */

#ifndef CSU_LAUNCHER_STATE_H
#define CSU_LAUNCHER_STATE_H

#include <stdint.h>

/** The shared block. Its counters and marks are read and changed with atomic operations only. */
typedef struct
{
    /** LAUNCHER_STATE_MARK, so that no other heap block passes for the state. */
    uint32_t mark;
    /** Set by the thread as its teardown starts: no handler is handed to paf after it, but for
     * the teardown's own (launcher_state_count_handler). */
    volatile uint32_t tearing_down;
    /** paf's handlers handed and not run yet; changed by the thread and by paf's job. */
    volatile uint32_t pending_handlers;
    /** The cancel hint's timer calls under way (app_cancel_hint.c), in paf's job. */
    volatile uint32_t hint_calls;
    /** Set by the thread as it asks paf to unload the save menu's view; cleared by paf's handler
     * once the view is gone. */
    volatile uint32_t view_unloading;
    /** Set by the thread as it asks paf to load webMAN's proxy as a view; cleared by paf's
     * handler, whether the view loaded or not. */
    volatile uint32_t forward_loading;
    /** Held while one context opens the save menu (item_menu_rule.h); taken by the launcher's
     * thread or by paf's job. */
    volatile uint32_t menu_opening;
} launcher_state;

/** Sets up a new block: marked, everything else 0. On the launcher's thread, once the VSH is up. */
void launcher_state_init(launcher_state *state);

/**
 * Whether a block is a launcher state.
 * @param state the block; may be NULL
 * @return 1 when it is non-NULL and carries LAUNCHER_STATE_MARK, else 0
 */
int launcher_state_valid(const launcher_state *state);

/**
 * Clears the mark before the launcher's thread frees the block, so that a CSU_LAUNCHER_STATE file
 * left behind names no state any more.
 */
void launcher_state_forget(launcher_state *state);

/**
 * Counts a paf handler about to be handed out, from whichever thread hands it: the launcher's
 * thread or paf's job.
 * @return 1 when counted; 0 once the teardown started: the handler must not be handed then, and is
 *         not counted
 */
int launcher_state_hand_handler(launcher_state *state);

/**
 * Counts a paf handler about to be handed out by the thread's own teardown, which waits for it;
 * counted whether or not the teardown started.
 */
void launcher_state_count_handler(launcher_state *state);

/**
 * In paf's job, as a handler's last step: the handler ran, and returns out of the module's code
 * now.
 * @param state NULL when the handler did not find it: the handler stays counted then, and the
 *        teardown waits on, as it cannot tell that the handler ran
 */
void launcher_state_handler_ran(launcher_state *state);

/** paf's handlers handed and not run yet. */
uint32_t launcher_state_pending(launcher_state *state);

/** In paf's job, as a cancel hint call's first step: the call runs in the module's code. */
void launcher_state_hint_call_begins(launcher_state *state);

/** In paf's job, as a cancel hint call's last step: the call returns out of the module's code now.
 */
void launcher_state_hint_call_ends(launcher_state *state);

/** The cancel hint's calls under way. */
uint32_t launcher_state_hint_calls(launcher_state *state);

/**
 * What the teardown's last step waits for: the handlers not run yet plus the cancel hint's calls
 * under way.
 */
uint32_t launcher_state_busy(launcher_state *state);

/** From the launcher's thread, as its teardown starts: no handler is handed any more. */
void launcher_state_begin_teardown(launcher_state *state);

/** Whether the thread's teardown started (launcher_state_begin_teardown()). */
int launcher_state_tearing_down(const launcher_state *state);

/**
 * Notes whether paf unloads the save menu's view: set by the thread as it asks paf to, cleared by
 * paf's handler once the view is gone.
 * @param state the launcher's state
 * @param unloading nonzero while the unload is under way, 0 once the view is gone
 */
void launcher_state_set_view_unloading(launcher_state *state, int unloading);

/** Whether paf unloads the save menu's view, as launcher_state_set_view_unloading() noted. */
int launcher_state_view_unloading(const launcher_state *state);

/**
 * Notes whether paf loads webMAN's proxy as a view: set by the thread as it asks paf to, cleared
 * by paf's handler once the load ended, loaded or not.
 * @param state the launcher's state
 * @param loading nonzero while the load is under way, 0 once it ended
 */
void launcher_state_set_forward_loading(launcher_state *state, int loading);

/** Whether paf loads webMAN's proxy, as launcher_state_set_forward_loading() noted. */
int launcher_state_forward_loading(const launcher_state *state);

/**
 * The launcher's state, from CSU_LAUNCHER_STATE; for paf's handlers, in paf's job. Reads a file; a
 * read that fails is tried again twice.
 * @return NULL when the file is missing or names no state
 */
launcher_state *launcher_state_find(void);

#endif
