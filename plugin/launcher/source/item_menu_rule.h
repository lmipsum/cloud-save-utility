// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The claim that lets one context at a time open the save menu (item_menu.h). The launcher's thread
 * and paf's job may both ask at once; the busy check, the target's write and the view's load are
 * not one step, so without the claim both could pass the check, the second write the target over
 * the first and the view be asked to load twice. The claim's rule works on a claim word and an
 * attempt its caller hands in, with no VSH call of its own, so that the host tests can pin it.
 */

#ifndef CSU_ITEM_MENU_RULE_H
#define CSU_ITEM_MENU_RULE_H

#include <stdint.h>

/**
 * An attempt to open the save menu, run while its caller holds the claim.
 * @param request what the attempt opens the menu for
 * @return 1 when the view's load was asked for, else 0
 */
typedef int (*item_menu_attempt)(void *request);

/**
 * Runs an attempt to open the save menu when no other context holds the claim: takes the claim
 * (0 to 1, compare-and-swap), runs the attempt and gives the claim back (1 to 0) on its every
 * outcome. A caller that finds the claim held gets 0, as for a menu open or loading already.
 * @param claim the claim word, 0 while nobody holds it
 * @param attempt the attempt
 * @param request handed to the attempt
 * @return the attempt's result; 0 when the claim was held
 */
int item_menu_rule_open_once(volatile uint32_t *claim, item_menu_attempt attempt, void *request);

#endif
