// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher_state.h"

#include <stddef.h>

#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "heap_address_file.h"

/** "CSUL" in ASCII: tells a launcher state from any other heap block. */
#define LAUNCHER_STATE_MARK 0x4353554cu
/** The reads of CSU_LAUNCHER_STATE launcher_state_find makes before it gives up. */
#define FIND_TRIES 3

void launcher_state_init(launcher_state *state)
{
    const launcher_state none = {.mark = LAUNCHER_STATE_MARK};
    *state = none;
}

int launcher_state_valid(const launcher_state *state)
{
    return state != NULL && state->mark == LAUNCHER_STATE_MARK;
}

void launcher_state_forget(launcher_state *state)
{
    state->mark = 0;
}

int launcher_state_hand_handler(launcher_state *state)
{
    // The count goes up before the teardown's mark is read, and the teardown marks before it reads
    // the count: a handler handed meanwhile is either refused or counted.
    __atomic_add_fetch(&state->pending_handlers, 1u, __ATOMIC_SEQ_CST);
    if (__atomic_load_n(&state->tearing_down, __ATOMIC_SEQ_CST) != 0)
    {
        __atomic_sub_fetch(&state->pending_handlers, 1u, __ATOMIC_SEQ_CST);
        return 0;
    }
    return 1;
}

void launcher_state_count_handler(launcher_state *state)
{
    __atomic_add_fetch(&state->pending_handlers, 1u, __ATOMIC_SEQ_CST);
}

void launcher_state_handler_ran(launcher_state *state)
{
    if (state == NULL)
    {
        csu_log("launcher state not found: a handler stays counted");
        return;
    }
    __atomic_sub_fetch(&state->pending_handlers, 1u, __ATOMIC_SEQ_CST);
}

uint32_t launcher_state_pending(launcher_state *state)
{
    return __atomic_load_n(&state->pending_handlers, __ATOMIC_SEQ_CST);
}

void launcher_state_hint_call_begins(launcher_state *state)
{
    __atomic_add_fetch(&state->hint_calls, 1u, __ATOMIC_SEQ_CST);
}

void launcher_state_hint_call_ends(launcher_state *state)
{
    __atomic_sub_fetch(&state->hint_calls, 1u, __ATOMIC_SEQ_CST);
}

uint32_t launcher_state_hint_calls(launcher_state *state)
{
    return __atomic_load_n(&state->hint_calls, __ATOMIC_SEQ_CST);
}

uint32_t launcher_state_busy(launcher_state *state)
{
    return launcher_state_pending(state) + launcher_state_hint_calls(state);
}

void launcher_state_begin_teardown(launcher_state *state)
{
    __atomic_store_n(&state->tearing_down, 1u, __ATOMIC_SEQ_CST);
}

int launcher_state_tearing_down(const launcher_state *state)
{
    return __atomic_load_n(&state->tearing_down, __ATOMIC_SEQ_CST) != 0;
}

void launcher_state_set_view_unloading(launcher_state *state, int unloading)
{
    __atomic_store_n(&state->view_unloading, unloading != 0 ? 1u : 0u, __ATOMIC_SEQ_CST);
}

int launcher_state_view_unloading(const launcher_state *state)
{
    return __atomic_load_n(&state->view_unloading, __ATOMIC_SEQ_CST) != 0;
}

void launcher_state_set_forward_loading(launcher_state *state, int loading)
{
    __atomic_store_n(&state->forward_loading, loading != 0 ? 1u : 0u, __ATOMIC_SEQ_CST);
}

int launcher_state_forward_loading(const launcher_state *state)
{
    return __atomic_load_n(&state->forward_loading, __ATOMIC_SEQ_CST) != 0;
}

launcher_state *launcher_state_find(void)
{
    // A paf handler that misses it stays counted, and the teardown waits on for it.
    for (int tries = 0; tries < FIND_TRIES; ++tries)
    {
        launcher_state *state =
            (launcher_state *)heap_address_file_read(CSU_LAUNCHER_STATE, sizeof(launcher_state));
        if (launcher_state_valid(state))
        {
            return state;
        }
    }
    return NULL;
}
