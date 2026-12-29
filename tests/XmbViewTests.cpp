// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "xmb/XmbView.h"

TEST(XmbViewIsReadFromTheLettersThePluginWrites)
{
    const XmbView newest = ParseXmbView("dt");
    CHECK(newest.sort == XmbSort::DateNewest && newest.group == XmbGroup::ByTitle);
    const XmbView title = ParseXmbView("ta\r\n");
    CHECK(title.sort == XmbSort::Title && title.group == XmbGroup::All);
    // A sort no longer offered, as an older launcher plugin kept it, is newest first; the group
    // stays.
    for (const char *text : {"oa", "sa", "xa"})
    {
        const XmbView view = ParseXmbView(text);
        CHECK(view.sort == XmbSort::DateNewest && view.group == XmbGroup::All);
    }
    const XmbView noGroup = ParseXmbView("tx");
    CHECK(noGroup.sort == XmbSort::Title && noGroup.group == XmbGroup::ByTitle);
    // A text of no letter known, or not of two, is the view before the user chose one.
    for (const char *text : {"", "d", "dta", "DT"})
    {
        const XmbView view = ParseXmbView(text);
        CHECK(view.sort == XmbSort::DateNewest && view.group == XmbGroup::ByTitle);
    }
}
