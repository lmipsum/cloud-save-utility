// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Every login from the XMB, as the user picks a user after a logout or switches users, goes through
 * the VSH's LoginXMB (login_xmb.h): explore_plugin's user selection, the Users column and the
 * other plugins that log a user in call it through its function descriptor, never by a branch of
 * their own. The hook swaps the descriptor's code word for its entry (login_hook_entry.S), so that
 * a login maps the folder row's lists to that user's (current_lists.h) first, on the login's own
 * thread, while the user who leaves is still logged in and before explore_plugin loads for the
 * next one; then the login goes on as the system's. The descriptor's TOC word stays the VSH's, so
 * a call never finds the two words apart. It is hooked only on the firmwares traced (4.82, 4.88),
 * its descriptor and code checked first.
 */

#ifndef CSU_LOGIN_HOOK_H
#define CSU_LOGIN_HOOK_H

/**
 * Hooks LoginXMB, on the launcher's thread once the XMB is up: by then the boot's own login, an
 * automatic one included, is done, which the launcher's first map covers (current_lists_follow()).
 * @return 1 when hooked, or hooked already; 0 when the firmware is not one traced: logins are not
 *         followed then
 */
int login_hook_install(void);

/**
 * Gives LoginXMB its own code word back, on the launcher's thread as it tears down. Then blocks for
 * half a second, for a login that is still in the module's code mapping the lists: the module may
 * be unloaded once this returns.
 */
void login_hook_remove(void);

#endif
