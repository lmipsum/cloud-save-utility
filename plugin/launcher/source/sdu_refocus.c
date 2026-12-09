// SPDX-License-Identifier: GPL-3.0-or-later
// The Saved Data Utility's save delegate's focus-in and focus-out are slots 5 and 6 of its
// interface at +0x30 (vtable 0x284cac), called with the save's PhXmItem, which the delegate's
// builder (0x11e158) keeps at +0x50: focus-in shows the save's texts on its row, and the info
// panel and PIC1, which focus-out takes away; focus-in keeps the delegate as the focused one in
// 0x2cab8c, focus-out sets that to 0. A dialog that takes the focus from the list has
// explore_plugin call focus-out; the focus's return to the list calls no focus-in.
#include "sdu_refocus.h"

#include <stddef.h>
#include <stdint.h>

#include "explore_command.h"
#include "explore_entry.h"
#include "explore_items.h"
#include "explore_query.h"
#include "menu_view.h"
#include "traced_code.h"
#include "vsh_memory.h"
#include "xmb_list.h"

#define FOCUS_AT 0x30u
#define FOCUS_VTABLE_ELF 0x284cacu
#define FOCUS_IN 5
#define FOCUS_IN_ELF 0x11e934u
#define SAVE_WIDGET 0x50u
// The save's focus-in: its thunk, where it reads the info panel ("lis r9; lwz r3, low(r9)") and
// keeps the delegate as the focused one ("lis r9; stw r29, low(r9)"); the delegate's builder keeps
// the PhXmItem at +0x50 ("stw r31, 0x50(r28)").
static const traced_word kFocusThunk[] = {{0, 0x3863ffd0u, TRACED_WHOLE},
                                          {4, 0x48000004u, TRACED_WHOLE}};
#define FOCUS_INFO_LIS 0x08u
#define FOCUS_INFO_LWZ 0x28u
#define FOCUS_FOCUSED_LIS 0x2cu
#define FOCUS_FOCUSED_STW 0x44u
#define SAVE_BUILD_WIDGET_AT 0xa4u
#define STW_R31_WIDGET 0x93fc0050u

typedef void (*focus_slot)(void *iface, void *widget);

int sdu_refocus_as_traced(const sdu_hook *hook, uint32_t delta)
{
    const uint32_t descriptor = memory_word(FOCUS_VTABLE_ELF + delta + 4u * FOCUS_IN);
    const uint32_t *focus_in = explore_code(FOCUS_IN_ELF);
    const uint32_t *build = explore_code(SDU_BUILD_ELF);
    const traced_word widget_kept[] = {{SAVE_BUILD_WIDGET_AT, STW_R31_WIDGET, TRACED_WHOLE}};
    return focus_in != NULL && build != NULL && explore_in_data(descriptor, delta) &&
           memory_word(descriptor) == (uint32_t)(uintptr_t)focus_in &&
           traced_code_matches(focus_in, kFocusThunk, sizeof kFocusThunk / sizeof kFocusThunk[0]) &&
           traced_loaded_address(focus_in, FOCUS_INFO_LIS, LIS_R9, FOCUS_INFO_LWZ, LWZ_R3_R9) ==
               hook->info &&
           traced_loaded_address(focus_in, FOCUS_FOCUSED_LIS, LIS_R9, FOCUS_FOCUSED_STW,
                                 STW_R29_R9) == hook->focused &&
           traced_code_matches(build, widget_kept, 1);
}

/**
 * The save delegate at a place of the current level's lists whose row is a PhXmItem. A PhXmItem
 * goes from row to row as the list scrolls, and a save keeps the one of its build, so only the
 * save at the item's own place is taken.
 * @return 0 when no save there has that row
 */
static uint32_t save_at(int place, uint32_t widget, uint32_t delta)
{
    uint32_t lists[EXPLORE_LISTS_MAX];
    const int count = explore_query_level_lists(0, lists, EXPLORE_LISTS_MAX);
    for (int l = 0; l < count; ++l)
    {
        uint32_t holders = 0;
        if (place >= explore_list_holders(lists[l], &holders))
        {
            continue;
        }
        const uint32_t delegate =
            explore_holder_delegate(memory_word(holders + 4u * (uint32_t)place), delta);
        if (delegate != 0 && memory_word(delegate + SAVE_WIDGET) == widget)
        {
            return delegate;
        }
    }
    return 0;
}

void sdu_refocus_round(sdu_hook *hook, uint32_t delta)
{
    if (!hook->refocus || menu_view_loaded())
    {
        return;
    }
    hook->refocus = 0;
    if (!hook->refocus_traced || memory_word(hook->focused) != 0)
    {
        return;
    }
    void *list = xmb_focused_list();
    const int place = list != NULL ? (int)xmb_list_focused_index(list) : -1;
    const uint32_t widget = place >= 0 ? (uint32_t)(uintptr_t)xmb_list_item(list, place) : 0;
    const uint32_t delegate = widget != 0 ? save_at(place, widget, delta) : 0;
    const uint32_t iface = delegate + FOCUS_AT;
    if (delegate == 0 || memory_word(iface) != FOCUS_VTABLE_ELF + delta)
    {
        return;
    }
    ((focus_slot)vtable_hook_slot(memory_word(iface), FOCUS_IN))((void *)(uintptr_t)iface,
                                                                 (void *)(uintptr_t)widget);
}
