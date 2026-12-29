// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * explore_plugin (4.82/4.88) finds its open lists as its command runner does (ELF 0x70a60,
 * 0x4973c, 0x1775c, 0x43848): the current category C is the last of the focused entry's
 * categories (explore_entry.h), the one above it the pointer before; C's open lists are the
 * pointers of its vector *(C+0x3c)..*(C+0x40), the deepest last; a list's stored query Q is
 * *(list+0x20) (0x49214). Q's URL is the text [*(Q+0x0c), *(Q+0x10)), in place at Q+0x30 when
 * short, else on the heap.
 */
#include "explore_query.h"

#include <stddef.h>

#include "explore_entry.h"
#include "heap_address_file.h"
#include "paf.h"
#include "vsh_memory.h"

#define LIST_QUERY 0x20
#define QUERY_URL_BEGIN 0x0c
#define QUERY_URL_END 0x10
#define QUERY_URL_IN_PLACE 0x30

int explore_query_level_lists(int from_end, uint32_t *lists, int room)
{
    const uint32_t focused = explore_focused_entry();
    uint32_t categories = 0;
    const int category_count = focused != 0
                                   ? explore_heap_vector(focused + EXPLORE_ENTRY_CATEGORIES, 4,
                                                         EXPLORE_VECTOR_MAX, &categories)
                                   : -1;
    const uint32_t category =
        category_count > from_end
            ? memory_word(categories + 4 * (uint32_t)(category_count - 1 - from_end))
            : 0;
    uint32_t vector = 0;
    const int count =
        explore_in_heap(category)
            ? explore_heap_vector(category + EXPLORE_CATEGORY_LISTS, 4, EXPLORE_VECTOR_MAX, &vector)
            : -1;
    if (count < 0 || count > room)
    {
        return -1;
    }
    for (int i = 0; i < count; ++i)
    {
        lists[i] = memory_word(vector + 4 * (uint32_t)i);
        if (!explore_in_heap(lists[i]))
        {
            return -1;
        }
    }
    return count;
}

int explore_query_lists(uint32_t *lists, int room)
{
    return explore_query_level_lists(0, lists, room);
}

uint32_t explore_query_parent_list(void)
{
    uint32_t lists[EXPLORE_LISTS_MAX];
    const int count = explore_query_level_lists(1, lists, EXPLORE_LISTS_MAX);
    return count > 0 ? lists[count - 1] : 0;
}

/**
 * Where a list's stored query URL is, of any scheme, as traced.
 * @param list the list's address
 * @param longest the most bytes taken
 * @param url receives where the URL is
 * @return 1 when found; 0 when the list has none, or a longer one
 */
static int stored_url(uint32_t list, uint32_t longest, explore_url *url)
{
    const uint32_t query = memory_word(list + LIST_QUERY);
    if (!explore_in_heap(query))
    {
        return 0;
    }
    const uint32_t begin = memory_word(query + QUERY_URL_BEGIN);
    const uint32_t end = memory_word(query + QUERY_URL_END);
    if (end <= begin || end - begin > longest ||
        !(begin == query + QUERY_URL_IN_PLACE || heap_address_file_range_valid(begin, end - begin)))
    {
        return 0;
    }
    url->address = begin;
    url->length = end - begin;
    return 1;
}

int explore_query_list_url(uint32_t list, explore_url *url)
{
    if (!stored_url(list, EXPLORE_URL_MAX - 1, url))
    {
        return 0;
    }
    static const char kScheme[] = "xmb://";
    for (uint32_t i = 0; i + 1 < sizeof kScheme; ++i)
    {
        if (i >= url->length || memory_byte(url->address + i) != (uint8_t)kScheme[i])
        {
            return 0;
        }
    }
    return 1;
}

int explore_query_list_text(uint32_t list, char *text, size_t room)
{
    explore_url url;
    if (room == 0 || !stored_url(list, (uint32_t)room - 1, &url))
    {
        return 0;
    }
    for (uint32_t i = 0; i < url.length; ++i)
    {
        text[i] = (char)memory_byte(url.address + i);
    }
    text[url.length] = '\0';
    return 1;
}

int explore_query_url(explore_url *url)
{
    uint32_t lists[EXPLORE_LISTS_MAX];
    const int count = explore_query_lists(lists, EXPLORE_LISTS_MAX);
    return count > 0 && explore_query_list_url(lists[count - 1], url);
}

void explore_url_copy(const explore_url *url, char *text)
{
    uint32_t i = 0;
    for (; i < url->length && i + 1 < EXPLORE_URL_MAX; ++i)
    {
        text[i] = (char)memory_byte(url->address + i);
    }
    text[i] = '\0';
}
