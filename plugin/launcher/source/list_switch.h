// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Switching the XMB list the user is on to the view the user chose, in place. explore_plugin
 * rebuilds an open list from its stored query (explore_query.h) on reload_list, and keeps each
 * list file it read by its name. So the file name in the query's URL, in
 * explore_plugin's memory, is overwritten with the chosen view's file name, which is as long, and
 * then reload_list is run.
 */

#ifndef CSU_LIST_SWITCH_H
#define CSU_LIST_SWITCH_H

#include "list_files.h"

/**
 * Which of the app's lists the list the user is on was opened from, and the view it shows. Reads
 * explore_plugin's memory only; called from the launcher's thread and from paf's job.
 * @param shown set to the view its file holds; XMB_VIEW_UNKNOWN letters when the file is the
 *        list's own name, or the list is none of the app's
 * @return LIST_FILE_NONE when it is none of the app's, or explore_plugin is not as traced
 */
enum list_file list_switch_current(xmb_view *shown);

/**
 * Switches the list the user is on to the view kept in CSU_VIEW_FILE. Nothing is written unless
 * the URL names one of the app's list files, and the view's file name is as long and another. A
 * game's folder is switched within the views by title, which it belongs to; a view of all saves
 * in one list switches its parent instead and closes the folder. On the launcher's thread only: it
 * reads CSU_VIEW_FILE and blocks while it waits for explore_plugin, up to 2 s for a list switched
 * in place, up to about 6 s when it leaves a game's folder (close_list taken, the folder closed,
 * reload_list taken: up to 2 s each; explore_command_wait.h).
 * @return 1 when the list was switched and reloaded, else 0
 */
int list_switch_to_kept_view(void);

#endif
