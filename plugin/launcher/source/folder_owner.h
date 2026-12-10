// SPDX-License-Identifier: GPL-3.0-or-later
// The folder row's own list file (CSU_FOLDER_LIST) is one file every user shares: its folder opens
// the menu of a list folder, the logged-in user's save or the signed-out lists (csu_paths.h),
// which the folder row's source names. The app points it at the user's lists as it writes them;
// as a user logs in, the launcher points it at that user's lists, or at the signed-out ones when
// the user has none, before explore_plugin reads it (launcher.c). Every list folder's path is as
// long, so the file changes in place.

#ifndef CSU_FOLDER_OWNER_H
#define CSU_FOLDER_OWNER_H

#include <stdint.h>

/** What the folder row's file was last pointed for. */
typedef struct
{
    /** The logged-in user's number; -1 before the first look. */
    int32_t user;
    /** Whether that user's list folder had the menu's file (CSU_MENU_LIST_FILE); -1 at first. */
    int has_menu;
} folder_owner_seen;

/** The look before the first, which every look differs from. */
#define FOLDER_OWNER_NOT_SEEN ((folder_owner_seen){-1, -1})

/**
 * Whether the folder row's file is to be looked at again: another user is logged in, or the
 * user's menu came or went, as the app wrote the user's lists or the user signed out.
 * @param seen what the file was last pointed for
 * @param user the logged-in user's number
 * @param has_menu whether that user's list folder has the menu's file
 */
int folder_owner_changed(const folder_owner_seen *seen, int32_t user, int has_menu);

/**
 * Points the folder row's own list file at the list folder a user's lists are in.
 * @param text the file, NUL-ended, which changes in place
 * @param user_folder the logged-in user's list folder (user_lists.h); "" when no user is known
 * @param user_has_menu whether that folder has the menu's file (CSU_MENU_LIST_FILE), without which
 *        the user has no lists and the signed-out ones are the user's
 * @return 1 when the text changed; 0 when it names that folder already, or names no list folder
 */
int folder_owner_point(char *text, const char *user_folder, int user_has_menu);

#endif
