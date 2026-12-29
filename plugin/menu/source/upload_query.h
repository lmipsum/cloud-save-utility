// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The query a copy of the console's own saves to the cloud lists them from, as the Saved Data
 * Utility's Copy Multiple does: explore_plugin hands the utility the query of the list the save is
 * in (ps3_savedata_plugin's 0x878, kept at 0x21050; the firmware version, and whether these are
 * ELF addresses or offsets, are not recorded), the user's saves, a game's group of them or a USB
 * device's, and the utility takes its own query of the user's saves only when none is handed.
 */

#ifndef CSU_UPLOAD_QUERY_H
#define CSU_UPLOAD_QUERY_H

#include "destination.h"

/**
 * The query an upload's selection lists the saves from.
 * @param source the saves' place: the logged-in user's or a USB device's
 * @param list_query the query of the save's list; "" when not known
 * @return list_query, or SDU_USER_SAVES_QUERY (sdu_queries.h) for the user's saves when it is not
 * known
 */
const char *upload_query(const destination *source, const char *list_query);

/**
 * Whether a list's query is of a game's group of the user's saves: explore_plugin makes a group's
 * list with the condition that the saves' folder names start with the game's (explore_plugin ELF
 * 0xe4840).
 */
int upload_query_is_group(const char *query);

#endif
