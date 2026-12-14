// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The conflict page of a copy of several saves, as the Saved Data Utility shows it for a save the
 * destination has already: the save's thumbnail and texts on the list page, the system's message
 * top right, and under it OK, where the destination refuses the save, or Overwrite and Save and
 * Do Not Save, where it takes it over its own, as the cloud does for the user's saves, and the
 * "Apply to All" box (a copy of ps3_savedata_plugin's page_plugin_select_ow_cnf). Everything here
 * runs in paf's job.
 */

#ifndef CSU_CONFLICT_PAGE_H
#define CSU_CONFLICT_PAGE_H

#include "batch_flow.h"

/**
 * @name The page's button column and its buttons
 * Named in csu_menu.json after ps3_savedata_plugin's widgets.
 * @{
 */
#define CONFLICT_PAGE_COLUMN "plane_cnf_cmdbtn"
#define CONFLICT_PAGE_OVERWRITE "cmdbtn_overwrite"
#define CONFLICT_PAGE_OK "cmdbtn_nosave"
#define CONFLICT_PAGE_APPLY "cmdbtn_chk_applyall"
/** @} */

/**
 * Shows the page for the save flow->conflict, opening it the first time.
 * @return 1 when it shows; 0 when the page could not be built
 */
int conflict_page_show(batch_flow *flow);

/** Hides the page's message, buttons and save for a question over it. */
void conflict_page_hide(batch_flow *flow);

/**
 * Hides the page's buttons and takes the save's thumbnail and texts away for the question whether
 * to overwrite, which shows over the page's message; O's hint is Back while it does.
 * conflict_page_resume shows them again.
 */
void conflict_page_hide_for_overwrite(batch_flow *flow);

/** Shows the page again and gives it the input, as after the question whether to cancel. */
void conflict_page_resume(batch_flow *flow);

/**
 * X on one of the page's buttons.
 * @param flow the open flow
 * @param button the pushed button's widget; one not of the page's buttons does nothing
 */
void conflict_page_push(batch_flow *flow, void *button);

/** Down on OK or Do Not Save: the focus moves to "Apply to All" while it shows. */
void conflict_page_focus_down(batch_flow *flow);

/** Up on OK or Do Not Save: the focus moves to "Overwrite and Save" while it shows. */
void conflict_page_focus_up(batch_flow *flow);

/**
 * A button gets or loses the focus: its glow follows, as the system's buttons have it.
 * @param button the button's widget
 * @param focused nonzero when it got the focus
 */
void conflict_page_focus(void *button, int focused);

#endif
