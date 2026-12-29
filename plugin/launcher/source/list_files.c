// SPDX-License-Identifier: GPL-3.0-or-later
#include "list_files.h"

#include "csu_paths.h"
#include "csu_text.h"
#include "sys_prx_for_user.h"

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

/**
 * Whether a letter of a file's name is a view's letter in capitals, of a kind (xmb_view.h).
 * @param letter the file name's letter
 * @param of_kind xmb_view_is_sort or xmb_view_is_group
 */
static int is_file_letter(char letter, int (*of_kind)(char))
{
    return letter == xmb_view_file_letter(letter) && of_kind(xmb_view_letter_of_file(letter));
}

/**
 * Whether a name is one of a list's variants: its stem, a view's sort and group letters, the
 * suffix.
 * @param name the name; need not be NUL-ended
 * @param length the name's bytes
 * @param stem the list's variant stem
 */
static int is_variant(const char *name, size_t length, const char *stem)
{
    const size_t stem_length = _sys_strlen(stem);
    const size_t suffix_length = sizeof CSU_LIST_SUFFIX - 1;
    return length == stem_length + 2 + suffix_length &&
           csu_text_equals_n(name, stem_length, stem) &&
           is_file_letter(name[stem_length], xmb_view_is_sort) &&
           is_file_letter(name[stem_length + 1], xmb_view_is_group) &&
           csu_text_equals_n(name + stem_length + 2, suffix_length, CSU_LIST_SUFFIX);
}

/** Whether a text starts with a user's list folder: the home, the user's digits, the save. */
static int is_user_folder(const char *folder)
{
    static const char kHome[] = CSU_USER_HOME_DIR;
    static const char kSave[] = CSU_USER_SAVE_IN_HOME;
    size_t at = sizeof kHome - 1;
    if (_sys_strncmp(folder, kHome, _sys_strlen(kHome)) != 0)
    {
        return 0;
    }
    for (size_t digit = 0; digit < CSU_USER_DIGITS; ++digit, ++at)
    {
        if (folder[at] < '0' || folder[at] > '9')
        {
            return 0;
        }
    }
    return _sys_strncmp(folder + at, kSave, _sys_strlen(kSave)) == 0;
}

size_t list_file_folder(const char *url)
{
    const size_t at = sizeof CSU_XMB_URL_HOST - 1;
    if (_sys_strncmp(url, CSU_XMB_URL_HOST, at) != 0)
    {
        return 0;
    }
    const char *folder = url + at;
    const int listed =
        _sys_strncmp(folder, CSU_SIGNED_OUT_DIR, _sys_strlen(CSU_SIGNED_OUT_DIR)) == 0 ||
        _sys_strncmp(folder, CSU_CURRENT_DIR, _sys_strlen(CSU_CURRENT_DIR)) == 0 ||
        is_user_folder(folder);
    return listed ? at + CSU_LIST_FOLDER_LENGTH : 0;
}

size_t list_file_path(const char *url, const char *name, char *path, size_t room)
{
    const size_t folder_end = list_file_folder(url);
    const size_t host = sizeof CSU_XMB_URL_HOST - 1;
    if (folder_end == 0 || room <= CSU_LIST_FOLDER_LENGTH)
    {
        return 0;
    }
    for (size_t i = host; i < folder_end; ++i)
    {
        path[i - host] = url[i];
    }
    path[CSU_LIST_FOLDER_LENGTH] = '\0';
    const size_t length = csu_text_append(path, CSU_LIST_FOLDER_LENGTH, room, name);
    return length == CSU_LIST_FOLDER_LENGTH + _sys_strlen(name) ? length : 0;
}

size_t list_file_rows_path(const char *url, char *rows, size_t room)
{
    return list_file_path(url, CSU_ROWS_FILE_NAME, rows, room);
}

int list_file_is_apps(const char *url)
{
    static const char kFolderRow[] = CSU_XMB_URL_HOST CSU_FOLDER_LIST_PATH;
    return _sys_strncmp(url, kFolderRow, _sys_strlen(kFolderRow)) == 0 ||
           list_file_folder(url) != 0;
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
    // A file of a list folder itself, not of a folder in it.
    if (list_file_folder(url) != start)
    {
        return LIST_FILE_NONE;
    }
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
            const size_t letters = _sys_strlen(kLists[i].variant_stem);
            view.sort = xmb_view_letter_of_file(name[letters]);
            view.group = xmb_view_letter_of_file(name[letters + 1]);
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
            const char letters[] = {xmb_view_file_letter(view.sort), xmb_view_file_letter(group),
                                    '\0'};
            size_t length = csu_text_append(name, 0, LIST_FILE_NAME_BYTES, kLists[i].variant_stem);
            length = csu_text_append(name, length, LIST_FILE_NAME_BYTES, letters);
            return csu_text_append(name, length, LIST_FILE_NAME_BYTES, CSU_LIST_SUFFIX);
        }
    }
    name[0] = '\0';
    return 0;
}
