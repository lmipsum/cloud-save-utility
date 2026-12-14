// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * How the XMB lists the saves in the cloud, as the user chose it in the save menu: two letters in
 * the app's game data (CSU_VIEW_FILE), the sort's and the group's, as the app's ParseXmbView reads
 * them.
 */

#ifndef CSU_XMB_VIEW_H
#define CSU_XMB_VIEW_H

/**
 * @name The letters, in the order the Sort By and Group Content submenus list them
 * Sorts: newest first ('d'), by title ('t'). Groups: a folder per game ('t'), all in one list
 * ('a').
 * @{
 */
#define XMB_VIEW_SORT_LETTERS "dt"
#define XMB_VIEW_GROUP_LETTERS "ta"
#define XMB_VIEW_SORTS 2
#define XMB_VIEW_GROUPS 2
/** @} */
/** The group of a folder per game, which the list files of each game's saves always use. */
#define XMB_VIEW_BY_TITLE 't'
/** The letter of a sort or a group that is not known. */
#define XMB_VIEW_UNKNOWN '-'

/** A view: one of XMB_VIEW_SORT_LETTERS and one of XMB_VIEW_GROUP_LETTERS. */
typedef struct
{
    char sort;  ///< One of XMB_VIEW_SORT_LETTERS.
    char group; ///< One of XMB_VIEW_GROUP_LETTERS.
} xmb_view;

/** Whether a letter is one of a sort's. */
int xmb_view_is_sort(char letter);

/** Whether a letter is one of a group's. */
int xmb_view_is_group(char letter);

/**
 * A view's letter as a list file's name has it: in capitals, as every name of the user's save's
 * files is (csu_paths.h). Any other byte stays as it is.
 */
char xmb_view_file_letter(char letter);

/** A list file name's letter as a view has it (xmb_view_file_letter()). */
char xmb_view_letter_of_file(char letter);

/**
 * The view the user chose last, read from CSU_VIEW_FILE. Without one, the app's default: newest
 * first, a folder per game. A letter outside its set, such as a sort no longer offered, is
 * replaced by its set's first letter; the other letter is kept.
 */
xmb_view xmb_view_read(void);

/**
 * Keeps a view for the app: writes it to CSU_VIEW_FILE.
 * @return 1 when it was written, else 0
 */
int xmb_view_write(xmb_view view);

#endif
