// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A question before a delete, as the Saved Data Utility asks it: what is to be deleted on a
 * full-screen page that is a copy of its own (ps3_savedata_plugin's page_plugin_delete), and over
 * it the system's Yes/No dialog. Everything here runs in paf's job.
 */

#ifndef CSU_CONFIRM_PAGE_H
#define CSU_CONFIRM_PAGE_H

#include "question_dialog.h"
#include "row_index_record.h"
#include "save_batch.h"

/**
 * The delete page's texts, by their widgets in csu_menu.json: those the system's Delete of an XMB
 * save row fills. Its sub-title and detail stay empty there, as the system leaves them.
 */
enum confirm_text
{
    CONFIRM_TITLE,
    CONFIRM_DATE,
    CONFIRM_SIZE,
    CONFIRM_TEXTS
};

/** A text of the page: UTF-8, or UTF-16 when units is set; an empty or NULL one is left empty. */
typedef struct
{
    const char *text;
    const unsigned short *units;
} confirm_value;

/**
 * Opens the page with its texts and the dialog with the question over it; the question is asked
 * even when the page cannot be built. When the dialog cannot open, the pages close again at once,
 * so the caller has nothing left to close either way.
 * @param view the save menu's view
 * @param values the page's texts, CONFIRM_TEXTS of them
 * @param question UTF-16, NUL-ended; the dialog copies it
 * @param on_answer gets the answer, which it hands to confirm_page_finish
 */
void confirm_page_open(int view, const confirm_value *values, const unsigned short *question,
                       question_answer on_answer);

/**
 * The saves a delete is for, by the value a field of the menu's target holds; NULL when the row
 * index lists none for it.
 */
typedef save_batch *(*confirm_batch)(const char *value);

/**
 * Takes a dialog's answer and closes the pages. Yes leaves the delete of several saves for the
 * app, as Delete Multiple does, and starts the app.
 * @param view the save menu's view
 * @param result the dialog's, 0 for Yes
 * @param batch_of the saves to delete, from the target's field
 * @param field the target's field the saves come from
 */
void confirm_page_finish(int view, int result, confirm_batch batch_of,
                         enum row_index_record_field field);

#endif
