// SPDX-License-Identifier: GPL-3.0-or-later
// The pairs themselves are checked against the system's in XmbListsTests.cpp.
#include "Check.h"

#include "xmb/SavedDataUtilityRow.h"

#include <string>

TEST(TheSavedDataUtilityRowNamesItsTableByItsKey)
{
    CHECK_EQUAL(std::string("\t\t\t<Query class=\"type:x-xmb/xmlsavedata-ps3\" key=\"csu_local\" "
                            "attr=\"csu_local\"/>\n"),
                SavedDataUtilityItem("csu_local"));
}
