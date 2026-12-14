// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The system's dialog over a full-screen page, as the Saved Data Utility shows its questions and
 * messages: on an empty page of its own, answered through a callback in paf's job. The functions
 * here open pages and widgets, so they must run in paf's job too.
 */

#ifndef CSU_QUESTION_DIALOG_H
#define CSU_QUESTION_DIALOG_H

#include "vsh_types.h"
#include "vshcommon.h"

/** What a dialog is, which sets its buttons as the Saved Data Utility's own of the kind. */
enum question_kind
{
    /** Yes and No, before saves are deleted. */
    QUESTION_DELETE,
    /** Yes and No, before a copy is cancelled. */
    QUESTION_CANCEL,
    /** Yes and No, before the user's saves are copied to the cloud. */
    QUESTION_COPY,
    /** A message with no answer but O. */
    QUESTION_NOTICE,
    /**
     * A message beside the save a page shows, where a question's text goes, without an answer of
     * its own: the page's O takes it away.
     */
    QUESTION_PAGE_NOTICE,
    /** Yes and No, before a save is overwritten, with room for the copy's media under the text. */
    QUESTION_OVERWRITE,
};

/**
 * @name A message beside the save a page shows
 * vsh::MessageDialog's type and icon as ps3_savedata_plugin opens its conflict page's message
 * (ELF 0x12750), without buttons.
 * @{
 */
#define QUESTION_PAGE_MESSAGE_TYPE 0x11
#define QUESTION_PAGE_MESSAGE_ICON 0xb
/** @} */

/**
 * @name Answers
 * The answer of Yes, and the answer of O. No is any other value, as the Saved Data Utility tells it
 * (ps3_savedata_plugin, ELF 0x1e8d0).
 * @{
 */
#define QUESTION_YES 0
#define QUESTION_BACK (-1)
/** @} */

/**
 * A dialog's answer, in paf's job, as the dialog starts to go by itself: it fades out, and is
 * deleted once faded (MessageDialog_SetDeleteHandler).
 * @param result QUESTION_YES for Yes, QUESTION_BACK for O, any other value for No
 * @param data the view as an integer for question_dialog_open; the caller's data for
 *        question_dialog_open_with_room
 */
typedef void (*question_answer)(int result, void *data);

/**
 * A dialog's text as the VSH's std::wstring, which a dialog copies as it opens: in place when it
 * fits, else pointing at the units, which must stay until then.
 * @param units UTF-16, NUL-ended
 */
vsh_wstring question_dialog_text(unsigned short *units);

/**
 * Opens a dialog on the view's dialog page, which gets the input; the dialog is kept for recovery
 * until question_dialog_answered.
 * @param view the save menu's view
 * @param text UTF-16, NUL-ended; the dialog copies it
 * @param kind sets the dialog's buttons
 * @param on_answer called once, in paf's job, with the answer
 * @return the dialog; NULL when it did not open
 */
void *question_dialog_open(int view, const unsigned short *text, enum question_kind kind,
                           question_answer on_answer);

/**
 * Lays widgets of the caller's own out in a dialog's room, in paf's job, each time the dialog has
 * laid itself out.
 * @param room where the room is on the dialog's base plane
 * @param data the data given to question_dialog_open_with_room
 */
typedef void (*question_layout)(message_dialog_room room, void *data);

/**
 * Opens a dialog as question_dialog_open does, with room under its text for widgets of the
 * caller's own (vsh::MessageDialog's open with room).
 * @param view the save menu's view
 * @param text UTF-16, NUL-ended; the dialog copies it
 * @param kind sets the dialog's buttons
 * @param on_answer called once, in paf's job, with the answer
 * @param room the room's height; 0 or less adds none
 * @param on_layout lays the caller's widgets out in the room
 * @param data the dialog's data, which on_layout and on_answer get, in place of the view
 * @return the dialog; NULL when it did not open
 */
void *question_dialog_open_with_room(int view, const unsigned short *text, enum question_kind kind,
                                     question_answer on_answer, float room,
                                     question_layout on_layout, void *data);

/**
 * Opens a QUESTION_PAGE_NOTICE without an answer on a page that is shown and gets the input: the
 * page's O takes it away itself (kept_notice_back, batch_question_back); the dialog is kept for
 * recovery until question_dialog_answered.
 * @param view the save menu's view
 * @param page the page's name
 * @param text UTF-16, NUL-ended; the dialog copies it
 * @return the dialog; NULL when it did not open
 */
void *question_dialog_open_on_page(int view, const char *page, const unsigned short *text);

/** To be called by an answer's handler first: the dialog is going, and recovery leaves it alone. */
void question_dialog_answered(void);

#endif
