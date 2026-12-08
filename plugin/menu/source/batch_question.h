// SPDX-License-Identifier: GPL-3.0-or-later
// A flow's questions over its pages, as the Saved Data Utility asks them: a question waits to open
// until X and O are up, an answered question's dialog fades out by itself, and the flow ends only
// once that dialog is deleted. Each tick of the flow (batch_tick.h) opens the waiting question,
// gives the input back to the page a dialog answered over, and ends a flow whose answered dialog's
// deletion is not told.

#ifndef CSU_BATCH_QUESTION_H
#define CSU_BATCH_QUESTION_H

#include "batch_flow.h"
#include "menu_finish.h"
#include "menu_text.h"
#include "question_dialog.h"

/**
 * Asks a question of a text over the pages once X and O are up, so the press that asked it does
 * not answer it, as the Saved Data Utility's input is locked until it asks (its 0x33a68); the flow
 * ends when its dialog does not open.
 * @param text the question's text, copied; BATCH_QUESTION_UNITS at most, more is left out
 * @param on_answer gets the answer, and is to call batch_question_take_answer first
 */
void batch_question_ask_text(batch_flow *flow, const unsigned short *text, enum question_kind kind,
                             question_answer on_answer);

/** Asks a question of a menu text over the pages, as batch_question_ask_text does. */
void batch_question_ask(batch_flow *flow, const menu_label *text, enum question_kind kind,
                        question_answer on_answer);

/**
 * Takes a question's answer, which comes as its dialog starts to fade out: the open flow notes the
 * dialog until it is deleted.
 * @return the open flow; NULL when none is open
 */
batch_flow *batch_question_take_answer(void);

/**
 * Ends the flow and the menu. After an answer, its pages are closed, its pool freed and the menu
 * unloaded only once the answered dialog is deleted, as the Saved Data Utility waits for a dialog's
 * deletion before it goes on (its 0x3b7d0): until then the dialog's callbacks may still come into
 * the menu, and its planes hold their textures. The first end asked for is the one kept; the flow
 * is not to be used once it ended.
 */
void batch_question_finish(batch_flow *flow, enum menu_end end);

/**
 * Has a page of the view and its widget get the input once the answered dialog is gone: a dialog
 * that answered takes the input back to its own page after its answer's handler.
 * @param widget NULL for the page alone
 */
void batch_question_refocus_page(batch_flow *flow, const char *page, void *widget);

/** Has the open list dialog get the input once the answered dialog is gone, likewise. */
void batch_question_refocus_list_dialog(batch_flow *flow);

/**
 * One tick of the flow's questions, in paf's job.
 * @return 0 when the flow ended or waits to end: the rest of the tick is not to touch its pages
 */
int batch_question_tick(batch_flow *flow);

#endif
