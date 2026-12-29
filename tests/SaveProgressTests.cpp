// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "SyncFixtures.h"

#include "sync/SaveProgress.h"

#include <string>

TEST(TimeLeftIsToldBySizeOnceTheSavesDoneTellEnough)
{
    const unsigned long long megabyte = 1024 * 1024;
    ScriptedDisplay display;
    HandClock clock;
    // Each save weighs its size and a megabyte more: 4 saves of 11 MB weigh 15 MB together.
    SaveProgress progress(display, clock, 4, 11 * megabyte);
    clock.now = 5;
    progress.Advance(megabyte);
    CHECK_EQUAL(std::string("Saves: 1 of 4"), display.overallTexts.back());
    // 4 MB took 24 s, so the 11 MB left take 66 s.
    clock.now = 24;
    progress.Advance(megabyte);
    CHECK_EQUAL(std::string("Saves: 2 of 4, about 1 min left"), display.overallTexts.back());
    // 6 MB took 60 s, so the last save's 9 MB take 90 s; nothing is left after it.
    clock.now = 60;
    progress.Advance(megabyte);
    CHECK_EQUAL(std::string("Saves: 3 of 4, about 2 min left"), display.overallTexts.back());
    clock.now = 150;
    progress.Advance(8 * megabyte);
    CHECK_EQUAL(std::string("Saves: 4 of 4"), display.overallTexts.back());
    CHECK_EQUAL(std::string("less than a minute left"), SaveProgress::TimeLeft(59));
    CHECK_EQUAL(std::string("about 1 min left"), SaveProgress::TimeLeft(89));
    CHECK_EQUAL(std::string("about 2 min left"), SaveProgress::TimeLeft(90));
}
