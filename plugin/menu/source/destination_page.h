// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The destination chooser of a copy, as the Saved Data Utility has it: "Select the destination."
 * over the system's list dialog of the destinations present. Everything here runs in paf's job.
 */

#ifndef CSU_DESTINATION_PAGE_H
#define CSU_DESTINATION_PAGE_H

#include "batch_flow.h"

/**
 * Opens the chooser on the list page. X on a destination sets flow->chosen and tells
 * batch_menu_destination_chosen; O tells batch_menu_back.
 * @return 1 when it opened
 */
int destination_page_open(batch_flow *flow);

/**
 * Opens the chooser faded out, without its prompt, for the app's copy of one save to the cloud: it
 * opens before the question whether to copy and stays behind it and the question whether to
 * overwrite, as the Saved Data Utility's copy of one save keeps its list of the destinations
 * behind its question (ps3_savedata_plugin, ELF 0x56d8, 0x8384; firmware not recorded). The list
 * takes the focus from the XMB's row, whose info panel and background picture explore_plugin takes
 * away with it; its rows take no input while a question is up.
 * @return 1 when it opened
 */
int destination_page_open_faded(batch_flow *flow);

#endif
