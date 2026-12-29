// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The XMB's info panel by a focused row (vshmain_ext.h), made as explore_plugin makes its own for
 * its rows. explore_plugin makes its one only for lists of its own rows that show it, so the app's
 * lists have none of it (measured): the launcher makes one of its own, on explore_plugin's pages,
 * whose widgets go with those pages.
 */

#ifndef CSU_CONTENT_INFO_H
#define CSU_CONTENT_INFO_H

/**
 * @name The panel's text parts a save row fills
 * explore_plugin (4.88, ELF 0x11ec58, 0x11ecd4).
 * @{
 */
#define CONTENT_INFO_SUBTITLE_PART 3
#define CONTENT_INFO_DETAIL_PART 2
/** @} */

/** The explore_plugin pages a panel's widgets are on. */
typedef struct
{
    void *back;  ///< expage_explore_bg
    void *front; ///< expage_explore_fg
} content_info_pages;

/**
 * A panel on explore_plugin's pages, laid out as for a save row. In paf's job, as the panel's
 * widgets are made on explore_plugin's pages.
 * @param made_on receives the pages the panel is made on
 * @return NULL when explore_plugin or its pages are not there, or the VSH's heap had no room
 */
void *content_info_new(content_info_pages *made_on);

/**
 * Whether the pages a panel was made on are still explore_plugin's: a page that was rebuilt, or
 * that went with explore_plugin, took the panel's widgets with it. From paf's job or the
 * launcher's thread; it only compares page addresses.
 * @param made_on the pages content_info_new gave
 */
int content_info_pages_kept(const content_info_pages *made_on);

/**
 * Deletes a panel content_info_new made. In paf's job while its pages are there; from the
 * launcher's thread only once they are gone (pages_alive 0), as the widgets then went with them.
 * @param info the panel
 * @param pages_alive 0 once its pages, and its widgets with them, are gone
 */
void content_info_delete(void *info, int pages_alive);

/**
 * Sets one of the panel's text parts from UTF-8. In paf's job.
 * @param info the panel
 * @param part CONTENT_INFO_SUBTITLE_PART or CONTENT_INFO_DETAIL_PART
 * @param text the text, NUL-ended
 * @return 0 when the VSH's heap had no room, and the part is unchanged
 */
int content_info_set_utf8(void *info, int part, const char *text);

/** Clears the panel's images, as a save row does before it shows its texts. In paf's job. */
void content_info_clear_images(void *info);

#endif
