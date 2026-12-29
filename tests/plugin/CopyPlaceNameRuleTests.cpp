// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * How a copy's source or destination is named, and how much of a USB device's title is kept.
 */
#include "../Check.h"

#include <string>

extern "C"
{
#include "copy_place_name_rule.h"
#include "destination.h"
}

TEST(TheCloudIsNamedByItsOwnName)
{
    const destination cloud{DESTINATION_CLOUD, 0, nullptr};

    const copy_place_form form = copy_place_name_form(&cloud, "");

    CHECK(form == COPY_PLACE_CLOUD);
}

TEST(AUsbDeviceIsNamedByItsTitle)
{
    const destination usb{DESTINATION_USB, 6, nullptr};

    const copy_place_form form = copy_place_name_form(&usb, "Stick");

    CHECK(form == COPY_PLACE_USB_TITLE);
}

TEST(AUsbDeviceWithoutATitleIsNamedByItsNumber)
{
    const destination usb{DESTINATION_USB, 6, nullptr};

    const copy_place_form form = copy_place_name_form(&usb, "");

    CHECK(form == COPY_PLACE_USB_NUMBER);
}

TEST(AUserIsNamedAsThisPs3)
{
    const destination user{DESTINATION_USER, 1, nullptr};

    const copy_place_form form = copy_place_name_form(&user, "");

    CHECK(form == COPY_PLACE_PS3);
}

TEST(ATitleThatFitsIsKeptWhole)
{
    char kept[8];

    copy_place_name_keep_title(kept, sizeof kept, "Stick");

    CHECK_EQUAL(std::string("Stick"), std::string(kept));
}

TEST(ALongTitleIsCutToItsRoom)
{
    char kept[6];

    copy_place_name_keep_title(kept, sizeof kept, "USB Stick");

    CHECK_EQUAL(std::string("USB S"), std::string(kept));
}

TEST(ALongTitleIsCutBeforeACharacterThatDoesNotFitWhole)
{
    char kept[6];

    // "Disk" then U+00E9, two bytes, of which only the first would fit beside the NUL.
    copy_place_name_keep_title(kept, sizeof kept, "Disk\xc3\xa9");

    CHECK_EQUAL(std::string("Disk"), std::string(kept));
}

TEST(NoTitleIsKeptEmpty)
{
    char kept[8] = "old";

    copy_place_name_keep_title(kept, sizeof kept, nullptr);

    CHECK_EQUAL(std::string(), std::string(kept));
}
