// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "TestConsole.h"

#include "launcher/CancelHintRequest.h"
#include "csu_paths.h"

#include <string>

TEST(CancelHintIsAskedForWithAFileThatTheWithdrawTakesAway)
{
    TestConsole console;
    console.MakeDirectories(CSU_TMP_ROOT);
    const std::string requestFile = CSU_CANCEL_HINT_REQUEST;
    CancelHintRequest hint(console, requestFile);
    hint.Ask();
    CHECK(console.Exists(requestFile));
    // Asked again as the bar shows again, it stays one ask.
    hint.Ask();
    CHECK_EQUAL(std::string(), console.Content(requestFile));
    hint.Withdraw();
    CHECK(!console.Exists(requestFile));
    // Nothing to take back is no failure.
    hint.Withdraw();
    CHECK(!console.Exists(requestFile));
}
