// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The dialog the save menu's view has open, named by the file CSU_DIALOG_OPEN
 * (heap_address_file.h): question_dialog.c keeps and forgets it there, kept_notice.c takes it away
 * on O, and the launcher's recovery of a stuck view (menu_recovery.c) drops it.
 */

#ifndef CSU_DIALOG_OPEN_FILE_H
#define CSU_DIALOG_OPEN_FILE_H

/**
 * Names an open dialog in CSU_DIALOG_OPEN, for recovery, which can take it away.
 * @param dialog the vsh::MessageDialog
 */
void dialog_open_keep(const void *dialog);

/** Deletes CSU_DIALOG_OPEN: the dialog is going, and recovery leaves it alone. */
void dialog_open_forget(void);

/**
 * Takes the dialog CSU_DIALOG_OPEN names away, as its answer would: it fades out and is deleted
 * once faded, and on_gone is told. Nothing happens when no dialog is named.
 * @param on_gone called as the dialog is deleted, in paf's job; it must call dialog_open_forget
 *        first, as question_dialog_answered does
 * @param data handed to on_gone
 */
void dialog_open_take_away(void (*on_gone)(void *data), void *data);

/**
 * Takes the dialog CSU_DIALOG_OPEN names away for recovery and deletes the file: any delete handler
 * the dialog has is taken away first, as its module may be released before the dialog is deleted.
 * Nothing more happens when no dialog is named.
 */
void dialog_open_drop(void);

#endif
