// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "TestConsole.h"

#include "app/Uninstall.h"
#include "csu_paths.h"

#include <string>
#include <vector>

TEST(TheUninstallLeavesTheLaunchersStatesToTheLauncher)
{
    TestConsole console;
    // The uninstall's request is the launcher's to take, as its states are.
    const std::vector<std::string> states{CSU_LAUNCHER_STATE, CSU_PAD_STATE, CSU_LAUNCHER_LOADED,
                                          CSU_UNINSTALL_REQUEST};
    for (const std::string &state : states)
    {
        console.Put(state, "heap", kWritten);
    }
    console.Put(CSU_QUERY_OPEN, "heap", kWritten);
    console.Put(CSU_LAUNCH_REQUEST, "launch", kWritten);
    console.Put(CSU_NOTIFY_REQUEST, "notice", kWritten);
    console.Put("/dev_hdd0/tmp/wm_request", "webMAN", kWritten);
    CHECK(RemoveFilesExcept(console, CSU_TMP_ROOT, states));
    for (const std::string &state : states)
    {
        CHECK(console.Exists(state));
    }
    CHECK(!console.Exists(CSU_QUERY_OPEN));
    CHECK(!console.Exists(CSU_LAUNCH_REQUEST));
    CHECK(!console.Exists(CSU_NOTIFY_REQUEST));
    CHECK(console.Exists("/dev_hdd0/tmp/wm_request"));
}

TEST(TheUninstallPutsASaveLeftAsideBackOnEachUsbDeviceAndLeavesNoWorkFolder)
{
    TestConsole console;
    // A copy to each device that ended with the save aside, the new folder not yet in place.
    console.Put("/dev_usb000/PS3/CSU_SAVE_WRITES/BLES00001-SAVE.old/DATA.BIN", "old", kWritten);
    console.Put("/dev_usb000/PS3/CSU_SAVE_WRITES/BLES00001-SAVE.new/DATA.BIN", "new", kWritten);
    console.MakeDirectories("/dev_usb000/PS3/SAVEDATA");
    console.Put("/dev_usb006/PS3/CSU_SAVE_WRITES/BLUS00002-AUTO.old/DATA.BIN", "aside", kWritten);
    console.MakeDirectories("/dev_usb006/PS3/SAVEDATA");

    const bool removed = CleanUpUsbSaveWrites(console);

    CHECK(removed);
    CHECK_EQUAL(std::string("old"),
                console.Content("/dev_usb000/PS3/SAVEDATA/BLES00001-SAVE/DATA.BIN"));
    CHECK_EQUAL(std::string("aside"),
                console.Content("/dev_usb006/PS3/SAVEDATA/BLUS00002-AUTO/DATA.BIN"));
    CHECK(!console.Exists("/dev_usb000/PS3/CSU_SAVE_WRITES"));
    CHECK(!console.Exists("/dev_usb006/PS3/CSU_SAVE_WRITES"));
}

namespace
{
// The launcher's states the uninstall waits on, and how it waits.
const std::vector<std::string> kLauncherStates{CSU_LAUNCHER_STATE, CSU_PAD_STATE};
const unsigned int kTeardownPoll = 100000;
const unsigned int kTeardownTimeout = 10000000;

/** Puts the launcher's states on the console, as a launcher that runs keeps them. */
void PutLauncherStates(TestConsole &console)
{
    for (const std::string &state : kLauncherStates)
    {
        console.Put(state, "heap", kWritten);
    }
}
} // namespace

TEST(TheUninstallWaitsUntilTheLauncherDeletedItsStates)
{
    TestConsole console;
    PutLauncherStates(console);
    unsigned int sleeps = 0;
    // The launcher tears down within three looks, its pad state first.
    const auto tearDown = [&](unsigned int waited)
    {
        CHECK_EQUAL(kTeardownPoll, waited);
        ++sleeps;
        if (sleeps == 2)
        {
            console.Remove(CSU_PAD_STATE);
        }
        if (sleeps == 3)
        {
            console.Remove(CSU_LAUNCHER_STATE);
        }
    };

    const LauncherTeardown end = AwaitLauncherTeardown(console, true, kLauncherStates,
                                                       kTeardownPoll, kTeardownTimeout, tearDown);

    CHECK(end == LauncherTeardown::TornDown);
    CHECK_EQUAL(3u, sleeps);
}

TEST(TheUninstallDeletesTheLaunchersStatesItselfOnlyOnTimeout)
{
    TestConsole console;
    PutLauncherStates(console);
    unsigned int slept = 0;

    const LauncherTeardown end =
        AwaitLauncherTeardown(console, true, kLauncherStates, kTeardownPoll, kTeardownTimeout,
                              [&](unsigned int waited) { slept += waited; });

    CHECK(end == LauncherTeardown::TimedOut);
    CHECK_EQUAL(kTeardownTimeout, slept);
    for (const std::string &state : kLauncherStates)
    {
        CHECK(!console.Exists(state));
    }
}

TEST(TheUninstallWithNoLauncherRunningWaitsForNothingAndDeletesNothing)
{
    TestConsole console;
    console.Put(CSU_LAUNCHER_STATE, "heap", kWritten);
    unsigned int sleeps = 0;

    const LauncherTeardown end =
        AwaitLauncherTeardown(console, false, kLauncherStates, kTeardownPoll, kTeardownTimeout,
                              [&](unsigned int) { ++sleeps; });

    CHECK(end == LauncherTeardown::NoLauncher);
    CHECK_EQUAL(0u, sleeps);
    CHECK(console.Exists(CSU_LAUNCHER_STATE));
}

TEST(TheUninstallWaitsNoLookForALauncherThatToreDownBefore)
{
    TestConsole console;
    unsigned int sleeps = 0;

    const LauncherTeardown end =
        AwaitLauncherTeardown(console, true, kLauncherStates, kTeardownPoll, kTeardownTimeout,
                              [&](unsigned int) { ++sleeps; });

    CHECK(end == LauncherTeardown::TornDown);
    CHECK_EQUAL(0u, sleeps);
}
