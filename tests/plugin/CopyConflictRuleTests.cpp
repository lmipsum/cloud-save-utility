// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Which destinations take a save over the save of its name there, as the Saved Data Utility's copy
 * does, and which refuse it.
 */
#include "../Check.h"

extern "C"
{
#include "copy_conflict_rule.h"
#include "destination.h"
}

namespace
{
const destination kLoggedIn{DESTINATION_USER, 1, nullptr};
} // namespace

TEST(TheCloudTakesASaveOverItsOwn)
{
    const destination cloud{DESTINATION_CLOUD, 0, nullptr};

    const int overwrites = copy_conflict_rule_overwrites(&cloud, &kLoggedIn);

    CHECK(overwrites);
}

TEST(AUsbDeviceTakesASaveOverItsOwn)
{
    const destination usb{DESTINATION_USB, 0, nullptr};

    const int overwrites = copy_conflict_rule_overwrites(&usb, &kLoggedIn);

    CHECK(overwrites);
}

TEST(TheLoggedInUserTakesASaveOverTheUsersOwn)
{
    const destination user{DESTINATION_USER, 1, nullptr};

    const int overwrites = copy_conflict_rule_overwrites(&user, &kLoggedIn);

    CHECK(overwrites);
}

TEST(AnotherUserRefusesASaveOfANameTheUserHas)
{
    const destination other{DESTINATION_USER, 2, nullptr};

    const int overwrites = copy_conflict_rule_overwrites(&other, &kLoggedIn);

    CHECK(!overwrites);
}

TEST(NoUserTakesASaveOverItsOwnWhenNoneIsKnownLoggedIn)
{
    const destination user{DESTINATION_USER, 1, nullptr};

    const int overwrites = copy_conflict_rule_overwrites(&user, nullptr);

    CHECK(!overwrites);
}
