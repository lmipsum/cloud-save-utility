// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Which lists the folder row opens (CSU_CURRENT_DIR): the logged-in user's, once the app wrote
 * them, which their menu's file (CSU_MENU_LIST_FILE) tells; the signed-out ones otherwise, as for
 * a user who never signed in or signed out, and with no user logged in.
 */

#ifndef CSU_CURRENT_LISTS_RULE_H
#define CSU_CURRENT_LISTS_RULE_H

/**
 * The list folder the folder row's lists are in.
 * @param user_folder the logged-in user's list folder (user_lists.h); "" when no user is known
 * @param user_has_menu whether that folder has the menu's file
 * @return user_folder when it has the menu's file and is CSU_LIST_FOLDER_LENGTH long; else
 *         CSU_SIGNED_OUT_DIR
 */
const char *current_lists_target(const char *user_folder, int user_has_menu);

#endif
