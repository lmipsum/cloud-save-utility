// SPDX-License-Identifier: GPL-3.0-or-later
#include "item_menu_rule.h"

/** The claim word's values. */
enum
{
    CLAIM_FREE = 0,
    CLAIM_HELD = 1,
};

int item_menu_rule_open_once(volatile uint32_t *claim, item_menu_attempt attempt, void *request)
{
    uint32_t expected = CLAIM_FREE;
    // GCC's builtins compile to lwarx/stwcx. on the PPU and need no library.
    if (!__atomic_compare_exchange_n(claim, &expected, CLAIM_HELD, 0, __ATOMIC_SEQ_CST,
                                     __ATOMIC_SEQ_CST))
    {
        return 0;
    }
    const int asked = attempt(request);
    __atomic_store_n(claim, CLAIM_FREE, __ATOMIC_SEQ_CST);
    return asked;
}
