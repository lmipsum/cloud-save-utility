// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The app's Copy and Copy Multiple on a save of the console's own, which the system's Saved Data
 * Utility lists in the Local Storage folder: its Options menu has them in place of its own
 * (sdu_options_hook.h), and the launcher leaves the save as the save menu's target (an L record,
 * row_index_record.h) before it loads the menu's view for them. Runs in paf's job, from the save
 * menu's events.
 */

#ifndef CSU_LOCAL_MENU_H
#define CSU_LOCAL_MENU_H

#include "menu_finish.h"
#include "menu_target.h"

/**
 * Runs the target's action: Copy has the app copy the save to the cloud; Copy Multiple chooses
 * among the saves of the save's list first (batch_menu.h, upload_query.h). Only the logged-in
 * user's saves and a USB device's are taken.
 * @param view the save menu's view
 * @param target an L record's
 * @return how the menu ends; MENU_END_PAGE_OPEN while a page shows
 */
enum menu_end local_menu_run(int view, const menu_target *target);

#endif
