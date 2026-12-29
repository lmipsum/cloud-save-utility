// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What a cloud save's thumbnail shows, as its icon field in the row index says: the icon's file,
 * explore_plugin's texture of its name, or the system's picture when the field is empty.
 */
#include "../Check.h"

extern "C"
{
#include "row_index_record.h"
#include "save_picture_rule.h"
}

#include <string>

namespace
{
const char kIconFile[] = "/dev_hdd0/home/00000001/savedata/BLES00001-A/ICON0.PNG";
} // namespace

TEST(AnIconFieldThatIsAPathIsAFile)
{
    const bool isFile = row_index_record_icon_is_file(kIconFile);

    CHECK(isFile);
}

TEST(AnIconFieldThatIsATexturesNameIsNoFile)
{
    const bool isFile = row_index_record_icon_is_file("tex_album_icon");

    CHECK(!isFile);
}

TEST(AnEmptyIconFieldIsNoFile)
{
    const bool isFile = row_index_record_icon_is_file("");

    CHECK(!isFile);
}

TEST(ASaveWhoseRowShowsAFileShowsThatFile)
{
    const save_picture picture = save_picture_of_row_icon(kIconFile);

    CHECK(picture.file == kIconFile);
    CHECK(std::string(picture.texture) == SAVE_PICTURE_NO_ICON_TEXTURE);
}

TEST(ASaveWhoseRowShowsATextureShowsThatTexture)
{
    const save_picture picture = save_picture_of_row_icon("item_tex_ps3util");

    CHECK(picture.file == nullptr);
    CHECK(std::string(picture.texture) == "item_tex_ps3util");
}

TEST(ASaveWhoseIconIsNotKnownShowsTheSystemsPicture)
{
    const save_picture picture = save_picture_of_row_icon("");

    CHECK(picture.file == nullptr);
    CHECK(std::string(picture.texture) == SAVE_PICTURE_NO_ICON_TEXTURE);
}
