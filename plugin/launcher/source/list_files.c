// SPDX-License-Identifier: GPL-3.0-or-later
#include "list_files.h"

#include "csu_paths.h"
#include "csu_text.h"

/** A list's files: its file name, and the stem of its variants. */
typedef struct
{
    enum list_file file;
    const char *file_name;
    const char *variant_stem;
} list_names;

static const list_names kLists[] = {
    {LIST_FILE_MENU, CSU_MENU_LIST_FILE, CSU_MENU_LIST_STEM},
    {LIST_FILE_SAVES, CSU_SAVES_LIST_FILE, CSU_SAVES_LIST_STEM},
    {LIST_FILE_GAMES, CSU_GAMES_LIST_FILE, CSU_GAMES_LIST_STEM},
};

#define LISTS (sizeof kLists / sizeof kLists[0])

/** Whether a name is one of a list's variants: its stem, a view's letters, the suffix. */
static int is_variant(const char *name, size_t length, const char *stem)
{
    const size_t stem_length = csu_text_length(stem);
    const size_t suffix_length = sizeof CSU_LIST_SUFFIX - 1;
    return length == stem_length + 2 + suffix_length &&
           csu_text_equals_n(name, stem_length, stem) && xmb_view_is_sort(name[stem_length]) &&
           xmb_view_is_group(name[stem_length + 1]) &&
           csu_text_equals_n(name + stem_length + 2, suffix_length, CSU_LIST_SUFFIX);
}

int list_file_is_apps(const char *url)
{
    static const char kAppLists[] = "xmb://localhost" CSU_LIST_DIR CSU_LIST_PREFIX;
    return csu_text_starts_with(url, kAppLists, NULL);
}

enum list_file list_file_in_url(const char *url, size_t *name_at, size_t *name_length)
{
    size_t end = 0;
    while (url[end] != '\0' && url[end] != '#')
    {
        ++end;
    }
    size_t start = end;
    while (start > 0 && url[start - 1] != '/')
    {
        --start;
    }
    *name_at = start;
    *name_length = end - start;
    for (size_t i = 0; i < LISTS; ++i)
    {
        if (csu_text_equals_n(url + start, end - start, kLists[i].file_name) ||
            is_variant(url + start, end - start, kLists[i].variant_stem))
        {
            return kLists[i].file;
        }
    }
    return LIST_FILE_NONE;
}

xmb_view list_file_view(const char *name, size_t length)
{
    xmb_view view = {XMB_VIEW_UNKNOWN, XMB_VIEW_UNKNOWN};
    for (size_t i = 0; i < LISTS; ++i)
    {
        if (is_variant(name, length, kLists[i].variant_stem))
        {
            const size_t letters = csu_text_length(kLists[i].variant_stem);
            view.sort = name[letters];
            view.group = name[letters + 1];
        }
    }
    return view;
}

size_t list_file_variant(enum list_file file, xmb_view view, char *name)
{
    for (size_t i = 0; i < LISTS; ++i)
    {
        if (kLists[i].file == file)
        {
            const char group = file == LIST_FILE_GAMES ? XMB_VIEW_BY_TITLE : view.group;
            const char letters[] = {view.sort, group, '\0'};
            size_t length = csu_text_append(name, 0, LIST_FILE_NAME_BYTES, kLists[i].variant_stem);
            length = csu_text_append(name, length, LIST_FILE_NAME_BYTES, letters);
            return csu_text_append(name, length, LIST_FILE_NAME_BYTES, CSU_LIST_SUFFIX);
        }
    }
    name[0] = '\0';
    return 0;
}
