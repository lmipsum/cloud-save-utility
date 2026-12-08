// SPDX-License-Identifier: GPL-3.0-or-later
// The Saved Data Utility hook's state (sdu_hook.h), which its parts share: the hook's timer and
// orchestration (sdu_hook.c), the Options menu's and segments' hook (sdu_options_hook.h), the look
// of the app's rows (row_look_hook.h) and the refocus after the menu (sdu_refocus.h).

#ifndef CSU_SDU_HOOK_STATE_H
#define CSU_SDU_HOOK_STATE_H

#include <stddef.h>
#include <stdint.h>

#include "launcher_state.h"
#include "sdu_hook.h"
#include "vsh_memory.h"
#include "vtable_hook.h"

// The Saved Data Utility's save delegate's builder, which the look of the app's rows copies and
// the refocus relies on.
#define SDU_BUILD_ELF 0x11e158u

struct sdu_hook
{
    /** The launcher's state, for the save menu the hook's Copy opens (item_menu.h). */
    launcher_state *launcher;
    /** The launcher thread's: xmb_plugin's page the timer was armed on; NULL before. */
    void *volatile armed_page;
    /** Set by the launcher; the timer then takes the hook away and sets released. */
    volatile uint32_t releasing;
    /** The timer's: the hook is taken away and the timer stopped, for the rest of the session. */
    volatile uint32_t released;
    /** Set by the launcher while another game is in front: the timer stops itself, and the
     * launcher arms it again once the game ended. Never set while releasing: the launcher ends it
     * before it tears down. */
    volatile uint32_t game_in_front;
    /** The launcher thread's: looks in a row, while releasing, that found no page and nothing of
     * explore_plugin's. */
    uint32_t quiet_rounds;
    /** The timer's: the data delta the checks ran for; 0 before. */
    uint32_t checked_delta;
    /** The timer's: the address of explore_plugin's open option menu; 0 when that word is not as
     * traced, and nothing is hooked then. */
    uint32_t menu_open;
    /** The timer's: the address of the Saved Data Utility's info panel. */
    uint32_t info;
    /** The timer's: the address of the Saved Data Utility's focused save delegate. */
    uint32_t focused;
    /** The timer's: the address of the pointer to the title of the USB device the Saved Data
     * Utility lists; 0 when not as traced, and a USB device is named by its number then. */
    uint32_t device_title_at;
    /** The timer's: whether the Saved Data Utility's interfaces are as traced, to be hooked. */
    uint32_t sdu_traced;
    /** The timer's: whether the module items of the app's rows are as traced, to be hooked. */
    uint32_t rows_traced;
    /** The timer's: whether the folder items of the app's game folders are as traced. */
    uint32_t folders_traced;
    /** The timer's: whether a save's focus-in is as traced, to be given again. */
    uint32_t refocus_traced;
    /** Set by the launcher as the save menu's view goes; the timer clears it once it is gone. */
    volatile uint32_t refocus;
    /** The copy of a save delegate's option interface's vtable (sdu_options_hook.h). */
    vtable_block option;
    /** The copy of the Saved Data Utility's segment interface's vtable (sdu_options_hook.h). */
    vtable_block segment;
    /** The copy of the app's rows' module item vtable (row_look_hook.h). */
    vtable_block row;
    /** The copy of the app's game folders' folder item vtable (row_look_hook.h). */
    vtable_block folder;
};

/**
 * The state a hooked object's vtable is in: the copy is one of its blocks.
 * @param object the hooked object or interface, which points to the block's slots
 * @param slots_offset offsetof(sdu_hook, <block>.slots)
 */
static inline sdu_hook *sdu_hook_of(const void *object, size_t slots_offset)
{
    return (sdu_hook *)(uintptr_t)(memory_word((uint32_t)(uintptr_t)object) - slots_offset);
}

#endif
