// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The app's list files, as an XMB list's URL names them. The folder row's own file is in the game
 * data (CSU_FOLDER_LIST); the rest are in a list folder: the logged-in user's save, the
 * signed-out lists, or the folder Cobra maps to either, which the folder row opens (csu_paths.h);
 * a file read there is read where the map leads. Each of the menu's, the saves' and the games'
 * lists has a file of its own name, which holds the view the app last wrote, and a variant for each
 * view of the same length, as the app's XmbMenuVariant, XmbSavesVariant and XmbGamesVariant name
 * them: "MENU.XML" and "M_<sort><group>.XML", "SAVES.XML" and "SA_<sort><group>.XML",
 * "GAMES.XML" and "GA_<sort>T.XML", the view's letters in capitals.
 */

#ifndef CSU_LIST_FILES_H
#define CSU_LIST_FILES_H

#include <stddef.h>

#include "xmb_view.h"

/** Which of the app's lists a file is. */
enum list_file
{
    /** None of the app's lists. */
    LIST_FILE_NONE,
    /** The menu's list: MENU.XML and its M_ variants. */
    LIST_FILE_MENU,
    /** The saves' list: SAVES.XML and its SA_ variants. */
    LIST_FILE_SAVES,
    /** The games' list: GAMES.XML and its GA_ variants. */
    LIST_FILE_GAMES,
};

/** Room for a list file's name and its NUL. */
#define LIST_FILE_NAME_BYTES 16

/**
 * The list folder a URL starts with: a user's, the signed-out lists' or the mapped one.
 * @param url the URL, NUL-ended
 * @return the bytes of the URL up to the folder's last slash; 0 when it starts with none
 */
size_t list_file_folder(const char *url);

/**
 * A file of the list folder a URL names.
 * @param url the URL, NUL-ended
 * @param name the file's name
 * @param path receives the file's path, NUL-ended
 * @param room path's bytes
 * @return the path's length; 0 when the URL starts with no list folder or the path does not fit
 */
size_t list_file_path(const char *url, const char *name, char *path, size_t room);

/**
 * The row index (CSU_ROWS_FILE_NAME) of the list folder a URL names.
 * @param url the URL, NUL-ended
 * @param rows receives the index's path, NUL-ended
 * @param room rows' bytes
 * @return the path's length; 0 when the URL starts with no list folder or the path does not fit
 */
size_t list_file_rows_path(const char *url, char *rows, size_t room);

/**
 * The app's list file a URL names: the name in a list folder, before its '#'.
 * @param url the URL, NUL-ended
 * @param name_at set to where the name starts
 * @param name_length set to the name's bytes
 * @return LIST_FILE_NONE when it is none of the app's
 */
enum list_file list_file_in_url(const char *url, size_t *name_at, size_t *name_length);

/**
 * Whether a URL names a list of the app's, its folder row's among them.
 * @param url the URL, NUL-ended
 */
int list_file_is_apps(const char *url);

/**
 * The view a list file holds, by its name.
 * @param name a name list_file_in_url found to be the app's; need not be NUL-ended
 * @param length the name's bytes
 * @return the variant's letters, as xmb_view.h has them; XMB_VIEW_UNKNOWN letters for a file of
 *         the list's own name, which holds whatever view the app wrote last
 */
xmb_view list_file_view(const char *name, size_t length);

/**
 * The name of a list's variant file for a view; the games' lists only exist grouped by title, so
 * their group letter is always XMB_VIEW_BY_TITLE's.
 * @param file the list
 * @param view the view's sort and group
 * @param name receives the name, NUL-ended; LIST_FILE_NAME_BYTES
 * @return the name's bytes; 0 for LIST_FILE_NONE
 */
size_t list_file_variant(enum list_file file, xmb_view view, char *name);

#endif
