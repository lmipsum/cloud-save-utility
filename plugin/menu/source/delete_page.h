// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A question before a delete, as the Saved Data Utility asks it: what is to be deleted on a
 * full-screen page that is a copy of its own (ps3_savedata_plugin's page_plugin_delete), and over
 * it the system's Yes/No dialog. Everything here runs in paf's job.
 */

#ifndef CSU_DELETE_PAGE_H
#define CSU_DELETE_PAGE_H

#include "question_dialog.h"
#include "row_index_record.h"
#include "save_batch.h"

/**
 * The delete page's texts, by their widgets in csu_menu.json: those the system's Delete of an XMB
 * save row fills. Its sub-title and detail stay empty there, as the system leaves them.
 */
enum delete_page_text
{
    DELETE_PAGE_TITLE,
    DELETE_PAGE_DATE,
    DELETE_PAGE_SIZE,
    DELETE_PAGE_TEXTS
};

/** A text of the page: UTF-8, or UTF-16 when units is set; an empty or NULL one is left empty. */
typedef struct
{
    const char *text;
    const unsigned short *units;
} delete_page_value;

/**
 * Opens the page with its texts, the Saved Data Utility's looks behind it, with the input, as under
 * the question; also under a notice in place of the question (kept_notice.h). A page that is not
 * built leaves what comes over it without the texts behind it.
 * @param view the save menu's view
 * @param values the page's texts, DELETE_PAGE_TEXTS of them
 */
void delete_page_show(int view, const delete_page_value *values);

/**
 * Opens the page with its texts and the dialog with the question over it; the question is asked
 * even when the page cannot be built. When the dialog cannot open, the pages close again at once,
 * so the caller has nothing left to close either way.
 * @param view the save menu's view
 * @param values the page's texts, DELETE_PAGE_TEXTS of them
 * @param question UTF-16, NUL-ended; the dialog copies it
 * @param on_answer gets the answer, which it hands to delete_page_finish
 */
void delete_page_open(int view, const delete_page_value *values, const unsigned short *question,
                      question_answer on_answer);

/**
 * The saves a delete is for, by the value a field of the menu's target holds; NULL when the row
 * index lists none for it.
 */
typedef save_batch *(*delete_page_batch)(const char *value);

/**
 * Takes a dialog's answer and closes the pages. Yes leaves the delete of several saves for the
 * app, as Delete Multiple does, and starts the app.
 * @param view the save menu's view
 * @param result the dialog's, 0 for Yes
 * @param batch_of the saves to delete, from the target's field
 * @param field the target's field the saves come from
 */
void delete_page_finish(int view, int result, delete_page_batch batch_of,
                        enum row_index_record_field field);

#endif
