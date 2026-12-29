// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The notice before a delete of saves in the cloud for a save this PS3's logged-in user has, which
 * the delete leaves in the cloud (kept_saves.h): a message with O alone beside the save, in
 * place of the question, as ps3_savedata_plugin's conflict page shows its message beside a save.
 * Its text is the save menu's own (csu_menu.json), as the system has none like it; it names no
 * save, as the page beside it shows the save. Everything here reads paf's views or opens its
 * pages, so it runs in paf's job.
 */

#ifndef CSU_KEPT_NOTICE_H
#define CSU_KEPT_NOTICE_H

#include "delete_page.h"

/** The notice's text, UTF-16, NUL-ended; NULL when the save menu's texts lack it. */
const unsigned short *kept_notice_text(void);

/**
 * Shows the notice on the delete page with the save's texts (delete_page_show), in place of the
 * delete question; the page gets the input, and its O takes the notice away (kept_notice_back).
 * Once the notice is gone, the pages close: the save was the delete's only one; they close at once
 * when the notice does not open.
 * @param view the save menu's view
 * @param values the delete page's texts, as the question would have them; DELETE_PAGE_TEXTS
 */
void kept_notice_open(int view, const delete_page_value *values);

/**
 * O on the delete page: takes the notice away, when one is shown there.
 * @param view the save menu's view
 */
void kept_notice_back(int view);

#endif
