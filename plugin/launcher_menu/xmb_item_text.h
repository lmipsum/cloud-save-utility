// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * An XMB item's texts, read from explore_plugin's widgets without changing them. The launcher's
 * thread reads them as well as paf's job.
 */

#ifndef CSU_XMB_ITEM_TEXT_H
#define CSU_XMB_ITEM_TEXT_H

#include <stddef.h>

/**
 * @name The GetText parts of an XMB item's title and info line, as explore_plugin reads them
 * @{
 */
#define ITEM_TITLE_PART 4
#define ITEM_INFO_PART 5
/** @} */

/**
 * One of an item's texts as NUL-ended UTF-8, cut to fit at a whole character.
 * @param item the item's widget (xmb_list_item())
 * @param part ITEM_TITLE_PART or ITEM_INFO_PART
 * @param text receives the text
 * @param room text's bytes; with none the text is left untouched
 * @return the text's length in bytes, without the NUL
 */
size_t xmb_item_text(void *item, int part, char *text, size_t room);

#endif
