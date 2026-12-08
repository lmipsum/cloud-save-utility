// SPDX-License-Identifier: GPL-3.0-or-later
// The query explore_plugin keeps for the XMB list the user is on: the xmb:// URL it rebuilds the
// list from on reload_list, which names the list file of the item that opened the list.

#ifndef CSU_EXPLORE_QUERY_H
#define CSU_EXPLORE_QUERY_H

#include <stddef.h>
#include <stdint.h>

// The longest URL taken; explore_plugin's of the app's lists are far shorter.
#define EXPLORE_URL_MAX 256

/** A URL in explore_plugin's memory: its first byte's address and its bytes, without a NUL. */
typedef struct
{
    uint32_t address;
    uint32_t length;
} explore_url;

// More open list levels than the XMB has.
#define EXPLORE_LISTS_MAX 16

/**
 * The open lists of explore_plugin's current category, one a folder level, the deepest last.
 * Every step is checked to be as traced; nothing is written.
 * @return their count; -1 when explore_plugin is not as traced, or they are more than room
 */
int explore_query_lists(uint32_t *lists, int room);

/**
 * The open lists of a folder level of the focused entry, as explore_query_lists returns them.
 * @param from_end 0 for the current level, 1 for the one above it, and so on
 */
int explore_query_level_lists(int from_end, uint32_t *lists, int room);

/**
 * The list of the folder level above the current one. Each open folder level is a category of its
 * own in the focused entry's categories, so the parent is the deepest list of the category before
 * the current one. Every step is checked to be as traced; nothing is written.
 * @return the list; 0 when there is no level above, or explore_plugin is not as traced
 */
uint32_t explore_query_parent_list(void);

/**
 * The stored query URL of one of explore_query_lists' lists.
 * @return 1 when it has one, as traced
 */
int explore_query_list_url(uint32_t list, explore_url *url);

/**
 * Copies the stored query URL of a list, of any scheme, NUL-ended.
 * @param room the text's room; a longer URL is not copied
 * @return 1 when it was copied
 */
int explore_query_list_text(uint32_t list, char *text, size_t room);

/**
 * Finds the stored query URL of the deepest open list of explore_plugin's current category, the
 * one the user is on. Every step is checked to be as traced; nothing is written.
 * @return 1 when found
 */
int explore_query_url(explore_url *url);

/**
 * Copies a URL out of explore_plugin's memory.
 * @param text receives it, NUL-ended; EXPLORE_URL_MAX bytes
 */
void explore_url_copy(const explore_url *url, char *text);

#endif
