// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The folder row's lists (CSU_CURRENT_DIR) as Cobra maps them (cobra_map.h): to the lists of a user
 * who logs in (current_lists_rule.h), from the launcher once the XMB is up and from the login hook
 * at every login after (login_hook.h); the app maps them as it writes a user's lists. The XMB reads
 * a list file only as its folder opens, so the map is in place before the user can open the row.
 */

#ifndef CSU_CURRENT_LISTS_H
#define CSU_CURRENT_LISTS_H

#include <stdint.h>

/**
 * Maps the folder row's lists to a user's, or to the signed-out ones. Runs on the launcher's thread
 * and, through the login hook, on the login's own thread: it only stats the user's menu file and
 * makes the map's system call, and touches nothing of the VSH's.
 * @param user the user's number; 0 when no user is logged in
 */
void current_lists_follow(int32_t user);

/**
 * Maps the folder row's lists back, from the launcher's thread as it tears down: the folder opens
 * empty then.
 */
void current_lists_forget(void);

#endif
