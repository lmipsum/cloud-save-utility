// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The query explore_plugin keeps for the XMB list the user is on: the xmb:// URL it rebuilds the
 * list from on reload_list, which names the list file of the item that opened the list. Every
 * function only reads explore_plugin's memory, checking each step to be as traced; they are called
 * both from the launcher's thread and from paf's job.
 */

#ifndef CSU_EXPLORE_QUERY_H
#define CSU_EXPLORE_QUERY_H

#include <stddef.h>
#include <stdint.h>

/**
 * The longest URL taken, with its NUL; explore_plugin's URLs of the app's lists are far shorter.
 */
#define EXPLORE_URL_MAX 256

/** A URL in explore_plugin's memory: its first byte's address and its bytes, without a NUL. */
typedef struct
{
    uint32_t address; ///< run-time address in the VSH's memory
    uint32_t length;  ///< bytes
} explore_url;

/** Room for more open list levels than the XMB has. */
#define EXPLORE_LISTS_MAX 16

/**
 * The open lists of explore_plugin's current category, the current folder level's (each open
 * folder level is a category of its own, explore_entry.h), the deepest last.
 * @param lists receives the lists' addresses; room words
 * @param room the most lists taken
 * @return their count; -1 when explore_plugin is not as traced, or there are more than room
 */
int explore_query_lists(uint32_t *lists, int room);

/**
 * The open lists of a folder level's category of the focused entry, the deepest last.
 * @param from_end 0 for the current level, 1 for the one above it, and so on
 * @param lists receives the lists' addresses; room words
 * @param room the most lists taken
 * @return their count; -1 when there is no such level, explore_plugin is not as traced, or there
 *         are more than room
 */
int explore_query_level_lists(int from_end, uint32_t *lists, int room);

/**
 * The list of the folder level above the current one: the deepest list of the focused entry's
 * category before the current one.
 * @return the list's address; 0 when there is no level above, or explore_plugin is not as traced
 */
uint32_t explore_query_parent_list(void);

/**
 * The stored query URL of one of explore_query_lists' lists, when it is an xmb:// URL.
 * @param list the list's address
 * @param url receives where the URL is
 * @return 1 when the list has an xmb:// URL shorter than EXPLORE_URL_MAX, as traced; else 0
 */
int explore_query_list_url(uint32_t list, explore_url *url);

/**
 * Copies the stored query URL of a list, of any scheme, NUL-ended.
 * @param list the list's address
 * @param text receives the URL
 * @param room the text's bytes; a URL that does not fit with its NUL is not copied
 * @return 1 when it was copied
 */
int explore_query_list_text(uint32_t list, char *text, size_t room);

/**
 * Finds the stored xmb:// query URL of the deepest open list of explore_plugin's current category,
 * the one the user is on.
 * @param url receives where the URL is
 * @return 1 when found
 */
int explore_query_url(explore_url *url);

/**
 * Copies a URL out of explore_plugin's memory; a longer one is cut at EXPLORE_URL_MAX - 1 bytes.
 * @param url where the URL is
 * @param text receives it, NUL-ended; EXPLORE_URL_MAX bytes
 */
void explore_url_copy(const explore_url *url, char *text);

#endif
