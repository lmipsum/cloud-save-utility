// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What a cloud save's thumbnail shows (save_thumbnail.h), as its XMB row's icon in the row index
 * says (row_index_record.h): the icon's file, or explore_plugin's texture of that name. A save
 * without an icon field shows the system's picture of a save without an icon.
 */

#ifndef CSU_SAVE_PICTURE_RULE_H
#define CSU_SAVE_PICTURE_RULE_H

/**
 * explore_plugin's texture a thumbnail shows when it has no icon file to show, or the file cannot
 * be decoded, as ps3_savedata_plugin's thumbnail does.
 */
#define SAVE_PICTURE_NO_ICON_TEXTURE "ps3sd_tex_default"

/** What a thumbnail shows. */
typedef struct
{
    /** The icon's file; NULL for none. */
    const char *file;
    /** explore_plugin's texture it shows when it shows no file. */
    const char *texture;
} save_picture;

/**
 * What a cloud save's thumbnail shows.
 * @param icon the save's icon field, unescaped, empty when not known; not NULL
 * @return the field's file, else its texture, else SAVE_PICTURE_NO_ICON_TEXTURE
 */
save_picture save_picture_of_row_icon(const char *icon);

#endif
