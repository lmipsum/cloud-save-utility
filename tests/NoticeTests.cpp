// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "sync/SaveBrowser.h"
#include "ui/CloudSaveText.h"
#include "ui/Notice.h"

#include <algorithm>
#include <string>
#include <vector>

TEST(NoticesTellResultsAndProblemsApart)
{
    CHECK(!Result("Sync cancelled.").problem);
    CHECK(Problem("Cannot reach Google.").problem);
}

TEST(ANotificationSaysTheAppsNameAndGoesOnOnOneLine)
{
    CHECK_EQUAL(std::string("Cloud Save Utility: sync cancelled. Try again."),
                NotificationLine(Result("Sync cancelled.\nTry again.")));
    // A word in capitals keeps them, and a count needs none.
    CHECK_EQUAL(std::string("Cloud Save Utility: PS3 saves."),
                NotificationLine(Result("PS3 saves.")));
    CHECK_EQUAL(std::string("Cloud Save Utility: 5 saves deleted from Cloud Storage."),
                NotificationLine(Result("5 saves deleted from Cloud Storage.")));
}

TEST(SavesKeptOnThePs3AreNamedUnderTheReasonAsFarAsTheDialogHasRoom)
{
    CHECK_EQUAL(std::string("This PS3 has these saves, so they stay in the cloud; delete them on "
                            "this PS3 first, or the next sync uploads them again:\nBLES00001-A\n"
                            "BLES00001-B"),
                KeptOnConsoleText(std::string(), {"BLES00001-A", "BLES00001-B"}));
    // Names longer than a dialog's 511 bytes: those that fit, then the count of the rest.
    std::vector<std::string> names;
    for (int n = 0; n < 40; ++n)
    {
        names.push_back("BLES0000" + std::to_string(n % 10) + "-SAVE-NAME-" + std::to_string(n));
    }
    const std::string text = KeptOnConsoleText("2 saves deleted from Cloud Storage.", names);
    CHECK(text.size() <= 511);
    CHECK(text.starts_with("2 saves deleted from Cloud Storage.\nThis PS3 has these saves"));
    const std::size_t lines = static_cast<std::size_t>(std::count(text.begin(), text.end(), '\n'));
    // The head, the reason, the names shown and the count line.
    const std::size_t shown = lines - 2;
    CHECK(text.ends_with("\n...and " + std::to_string(names.size() - shown) + " more."));
}
