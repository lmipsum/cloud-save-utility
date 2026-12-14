// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The save menu's actions for one of the app's save rows.
 */

#ifndef CSU_SAVE_MENU_H
#define CSU_SAVE_MENU_H

#include "menu_finish.h"
#include "menu_rows.h"
#include "menu_target.h"

/**
 * Runs a save's action, the option menu closed already: Copy chooses where the save goes, then has
 * the app copy it; Delete asks first, then has the app delete the save in the cloud, or only shows
 * a notice that the save stays there when the logged-in user has it (kept_notice.h); Information
 * shows the save's information page; Delete Multiple and Copy Multiple choose the saves of the
 * row's list first (batch_menu.h). Runs in paf's job, from the save menu's events.
 * @param view the save menu's view
 * @param action the action the user chose on the option menu
 * @param target the save's, a ROW_INDEX_RECORD_SAVE record
 * @return how the menu ends; MENU_END_PAGE_OPEN while a page shows
 */
enum menu_end save_menu_run(int view, enum menu_action action, const menu_target *target);

#endif
