// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The save menu's copies and deletes of several saves, and the copies of the console's own saves to
 * the cloud, from the first of their full-screen pages to the action left for the app: which page
 * follows which, as in the Saved Data Utility. The pages tell it what the user did. Everything
 * here runs in paf's job.
 */

#ifndef CSU_BATCH_MENU_H
#define CSU_BATCH_MENU_H

#include "batch_flow.h"
#include "menu_finish.h"
#include "menu_target.h"
#include "save_batch.h"

/**
 * Copy on a save's row: the destination chooser, then the copy; when the destination has the save
 * already, the questions whether to overwrite it, or the system's refusal at another user.
 * @param view the save menu's view
 * @param target the save's row, a ROW_INDEX_RECORD_SAVE record
 * @return MENU_END_PAGE_OPEN once a page shows, which ends the menu itself; else MENU_END_CLOSE
 */
enum menu_end batch_menu_copy_save(int view, const menu_target *target);

/**
 * Copy on a game's row: the destination chooser for all the game's saves, then the conflict page
 * for each save the destination has already, then the copy of the others.
 * @param view the save menu's view
 * @param target the game folder's row, a ROW_INDEX_RECORD_GAME record
 * @return as batch_menu_copy_save
 */
enum menu_end batch_menu_copy_game(int view, const menu_target *target);

/**
 * Copy Multiple or Delete Multiple on a save's row: the selection page of the saves of the row's
 * list, then the copy's pages as for a game's, or the system's delete question, after a notice
 * for each ticked save the logged-in user has, which the delete leaves out (kept_saves.h).
 * @param view the save menu's view
 * @param kind BATCH_COPY_SELECTED or BATCH_DELETE_SELECTED
 * @param target the save's row, a ROW_INDEX_RECORD_SAVE record; its list's saves are offered
 * @return as batch_menu_copy_save
 */
enum menu_end batch_menu_select(int view, enum batch_kind kind, const menu_target *target);

/**
 * The app's Copy on a save of the console's own: the save goes to the cloud. The system's question
 * whether to copy the saved data shows first, as Copy Multiple asks it; after Yes, when the cloud
 * has a save of the name, the system's question whether to overwrite it, as the Saved Data
 * Utility's copy asks it. The app asks it again only of a save the cloud got since its saves were
 * listed, or when they could not be read.
 * @param view the save menu's view
 * @param source the save's place: the logged-in user's saves or a USB device's
 * @param name the save's folder name
 * @param device a USB device's title, which the overwrite question names it by; "" when not known
 * @return as batch_menu_copy_save: the app starts once the flow ends with the copy left for it
 */
enum menu_end batch_menu_upload_save(int view, const destination *source, const char *name,
                                     const char *device);

/**
 * The app's Copy Multiple on a save of the console's own: the selection page of the saves of its
 * place, then the system's question whether to copy them, then the conflict page for each save
 * the cloud has already.
 * @param view the save menu's view
 * @param source the saves' place: the logged-in user's or a USB device's
 * @param query the system's query the selection lists them from; BATCH_QUERY_BYTES at most
 * @param device a USB device's title, which the overwrite question names it by; "" when not known
 * @return as batch_menu_copy_save
 */
enum menu_end batch_menu_upload(int view, const destination *source, const char *query,
                                const char *device);

/**
 * Delete on a game's row when the logged-in user has some of its saves: a notice for each of those,
 * with the save behind it, then the question of the rest on the delete page, as without the
 * notices, then the app deletes them in the cloud; with no save left, the menu ends.
 * @param view the save menu's view
 * @param saves the game's saves, those the user has kept already (kept_saves_leave_out); the flow
 *        owns them from then on
 * @return as batch_menu_copy_save
 */
enum menu_end batch_menu_delete_game(int view, save_batch *saves);

/** OK on the selection page, with saves ticked. */
void batch_menu_selection_done(batch_flow *flow);

/**
 * O on the selection page, its list or its panel, or on the chooser: the selection, or the chooser
 * of a copy without one, ends the flow.
 */
void batch_menu_back(batch_flow *flow);

/**
 * X on a destination: flow->chosen is set. A single save the destination has asks whether to
 * overwrite it, or is refused where the destination never takes it over (batch_menu_overwrites).
 */
void batch_menu_destination_chosen(batch_flow *flow);

/**
 * Whether the flow's destination takes a save over the save of its name there, as
 * copy_conflict_rule.h decides it for the logged-in user; else the destination refuses it.
 * @param flow the open flow, its destination chosen
 * @return 1 when it does, 0 when it refuses the save
 */
int batch_menu_overwrites(const batch_flow *flow);

/**
 * The conflict page's answer for the save it showed, or for all saves it would show: overwritten,
 * or left out.
 * @param flow the open flow
 * @param overwrite 1 to overwrite the destination's save, 0 to leave the save out
 * @param apply_to_all 1 to answer the remaining conflicts alike
 */
void batch_menu_conflict_answered(batch_flow *flow, int overwrite, int apply_to_all);

/**
 * "Overwrite and Save" on the conflict page: the system's question whether to overwrite, for the
 * save or, with "Apply to All", for all; Yes answers the page so, No and O show it again.
 */
void batch_menu_ask_overwrite(batch_flow *flow);

/** O on the conflict page: the system's question whether to cancel the copy. */
void batch_menu_ask_cancel(batch_flow *flow);

#endif
