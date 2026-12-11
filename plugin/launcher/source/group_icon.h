// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The size the Saved Data Utility gives a save's icon in its folder of a game's saves, by the
 * image's aspect (explore_plugin's 0xe6434, an ELF address; firmware version not recorded): a wide
 * image fills the frame's width, any other its height.
 */

#ifndef CSU_GROUP_ICON_H
#define CSU_GROUP_ICON_H

/** An icon's size in a game's folder. */
typedef struct
{
    float width;
    float height;
} group_icon_size;

/**
 * The size of an icon in a game's folder.
 * @param aspect the image's width by its height, more than 0
 */
group_icon_size group_icon_size_of(float aspect);

#endif
