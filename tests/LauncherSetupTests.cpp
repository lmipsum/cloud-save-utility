// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "TestConsole.h"

#include "launcher/LauncherSetup.h"
#include "sync/LocalStorage.h"
#include "csu_paths.h"

#include <ctime>
#include <string>

namespace
{
// The app's game data, which the app makes as it starts, its backups' folder in it.
const char kLauncherData[] = "/dev_hdd0/game/CSUT00001DATA/USRDIR";
const LauncherPlace kLauncherPlace{"/dev_hdd0/game/CSUT00001/USRDIR/plugins/launcher.sprx",
                                   "/dev_hdd0/boot_plugins.txt", CSU_BACKUP_DIR,
                                   "/dev_hdd0/tmp/csu/launcher_loaded"};
// When the tests set the launcher up: 2026-11-29 12:00:00 UTC, which names the boot list's copy.
const std::time_t kSetUp = 1795953600;
const std::string kBootListCopy = CSU_BACKUP_DIR "boot_plugins.txt.20261129-120000";
// The boot list's line of the plugin, where the app brings it.
const std::string kLauncherLine = "/dev_hdd0/game/CSUT00001/USRDIR/plugins/launcher.sprx\r\n";

/** Notes the plugin file as the launcher does once the console started with it. */
void LauncherStarts(TestConsole &console)
{
    FileStatus status = {0, 0};
    console.Status(kLauncherPlace.bundled, status);
    console.Put(kLauncherPlace.loadedFile, LauncherStamp(status), kWritten);
}
} // namespace

TEST(BootListGetsThePluginLineOnceAndKeepsTheOthers)
{
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx";
    CHECK_EQUAL(std::string("/p.sprx\r\n"), WithBootLine("", "/p.sprx"));
    // A last line without its end is ended before the plugin's goes after it.
    CHECK_EQUAL(webman + "\r\n/p.sprx\r\n", WithBootLine(webman, "/p.sprx"));
    CHECK_EQUAL(webman + "\n/p.sprx\r\n", WithBootLine(webman + "\n", "/p.sprx"));
    // A list that names the plugin already, whatever its line end, stays as it is.
    const std::string listed = "/p.sprx \r\n" + webman;
    CHECK_EQUAL(listed, WithBootLine(listed, "/p.sprx"));
    CHECK_EQUAL(webman + "\r\n/p.sprx.old\r\n/p.sprx\r\n",
                WithBootLine(webman + "\r\n/p.sprx.old\r\n", "/p.sprx"));
}

TEST(LauncherIsSetUpOnceAndAgainWhenTheAppBringsAnother)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin 1", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    std::string content;
    CHECK(console.Read(kLauncherPlace.bootList, content) && content == webman + kLauncherLine);
    // The list as it was is kept before the plugin's line is added.
    CHECK_EQUAL(webman, console.Content(kBootListCopy));
    // Until the console started with it, the plugin does not run.
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    LauncherStarts(console);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Unchanged);
    // An update brings another plugin, which runs from the next start; the boot list stays.
    // A size of its own, as the test's files all share one change time.
    console.Put(kLauncherPlace.bundled, "plugin 22", kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    CHECK_EQUAL(webman + kLauncherLine, console.Content(kLauncherPlace.bootList));
    LauncherStarts(console);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Unchanged);
}

TEST(EachBootListTheLineIsAddedToIsKeptAsACopyOfItsOwn)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    const std::string other = "/dev_hdd0/plugins/other.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    // The user's own list without the line: it is added again, and this list is kept too.
    console.Put(kLauncherPlace.bootList, other, kWritten);

    const LauncherSetup setup = SetUpLauncher(console, kLauncherPlace, kSetUp);

    CHECK(setup == LauncherSetup::Changed);
    CHECK_EQUAL(other + kLauncherLine, console.Content(kLauncherPlace.bootList));
    CHECK_EQUAL(webman, console.Content(kBootListCopy));
    CHECK_EQUAL(other, console.Content(kBootListCopy + "-2"));
}

TEST(ALauncherNotedFromAnotherFileNeedsARestart)
{
    TestConsole console;
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, kLauncherLine, kWritten);
    const FileStatus older = {std::string("plugin").size(), kWritten - 60};
    console.Put(kLauncherPlace.loadedFile, LauncherStamp(older), kWritten);

    const LauncherSetup setup = SetUpLauncher(console, kLauncherPlace, kSetUp);

    CHECK(setup == LauncherSetup::Changed);
    CHECK_EQUAL(kLauncherLine, console.Content(kLauncherPlace.bootList));
}

TEST(ALaunchersStampIsItsSizeAndChangeTimeInHex)
{
    const std::string stamp = LauncherStamp({0x1234, static_cast<std::time_t>(0x6a0b1c2d)});

    CHECK_EQUAL(std::string("00001234 6a0b1c2d"), stamp);
}

TEST(LauncherOnAConsoleWithoutABootListStartsOne)
{
    TestConsole console;
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    std::string content;
    CHECK(console.Read(kLauncherPlace.bootList, content) && content == kLauncherLine);
    CHECK(!console.Exists(CSU_BACKUP_DIR));
    // An app built without the plugin leaves everything as it is.
    TestConsole without;
    CHECK(SetUpLauncher(without, kLauncherPlace, kSetUp) == LauncherSetup::Failed);
    CHECK(!without.Exists(kLauncherPlace.bootList));
}

TEST(ABootListLeftOnlyUnderTheAppsNameGetsNoNewList)
{
    TestConsole console;
    const std::string kept = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList + ".csu.bak", kept, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Failed);
    CHECK(!console.Exists(kLauncherPlace.bootList));
    CHECK_EQUAL(kept, console.Content(kLauncherPlace.bootList + ".csu.bak"));
}

TEST(TheBootListIsReplacedWholeOrNotAtAll)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    // The new list cannot take the old one's place: the old one stays as it was.
    console.FailRenamesTo(kLauncherPlace.bootList);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Failed);
    console.FailRenamesTo(std::string());
    CHECK_EQUAL(webman, console.Content(kLauncherPlace.bootList));
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    CHECK_EQUAL(webman + kLauncherLine, console.Content(kLauncherPlace.bootList));
    CHECK(!console.Exists(kLauncherPlace.bootList + ".csu.bak"));
    CHECK(!console.Exists(kLauncherPlace.bootList + ".csu.new"));
}

TEST(ABootListLeftOnlyUnderTheAppsNameIsLeftAlone)
{
    TestConsole console;
    const std::string kept = "/dev_hdd0/plugins/webftp_server.sprx\r\n" + kLauncherLine;
    console.Put(kLauncherPlace.bootList + ".csu.bak", kept, kWritten);
    CHECK(!RemoveLauncher(console, kLauncherPlace));
    CHECK(!console.Exists(kLauncherPlace.bootList));
    CHECK_EQUAL(kept, console.Content(kLauncherPlace.bootList + ".csu.bak"));
}

TEST(BootListLosesOnlyThePluginsLineWithEveryOtherLineEnd)
{
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx";
    const std::string ours = "/p.sprx";
    for (const std::string &list :
         {std::string(""), webman + "\r\n", webman + "\n", webman, webman + "\r\n/p.sprx.old\n"})
    {
        // Taking the line out takes away what adding it added; only a last line without its end
        // keeps the end it was given.
        const bool ended = list.empty() || list.back() == '\n';
        CHECK_EQUAL(ended ? list : list + "\r\n", WithoutBootLine(WithBootLine(list, ours), ours));
    }
    CHECK_EQUAL(webman + "\n", WithoutBootLine(webman + "\n/p.sprx \r\n", ours));
    CHECK_EQUAL(webman + "\r\n", WithoutBootLine("/p.sprx\r\n" + webman + "\r\n/p.sprx", ours));
    CHECK_EQUAL(std::string(""), WithoutBootLine("/p.sprx\r\n", ours));
    CHECK_EQUAL(std::string("/p.sprx.old\r\n/dev_hdd0/p.sprx\n"),
                WithoutBootLine("/p.sprx.old\r\n/dev_hdd0/p.sprx\n", ours));
}

TEST(LauncherComesOutOfTheBootListAndItsFileStaysForTheAppsDelete)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);

    const bool removed = RemoveLauncher(console, kLauncherPlace);

    CHECK(removed);
    CHECK(!LauncherInPlace(console, kLauncherPlace));
    CHECK_EQUAL(webman, console.Content(kLauncherPlace.bootList));
    CHECK(console.Exists(kLauncherPlace.bundled));
    CHECK(!console.Exists(kLauncherPlace.bootList + ".csu.bak"));
    CHECK(!console.Exists(kLauncherPlace.bootList + ".csu.new"));
}

TEST(LauncherRemovedAgainLeavesTheBootListAsItWas)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    CHECK(RemoveLauncher(console, kLauncherPlace));

    const bool removedAgain = RemoveLauncher(console, kLauncherPlace);

    CHECK(removedAgain);
    CHECK_EQUAL(webman, console.Content(kLauncherPlace.bootList));
}

TEST(LauncherAloneInTheBootListTakesTheListWithIt)
{
    TestConsole alone;
    alone.Put(kLauncherPlace.bundled, "plugin", kWritten);
    alone.MakeDirectories(kLauncherData);
    CHECK(SetUpLauncher(alone, kLauncherPlace, kSetUp) == LauncherSetup::Changed);

    const bool removed = RemoveLauncher(alone, kLauncherPlace);

    CHECK(removed);
    CHECK(!alone.Exists(kLauncherPlace.bootList));
}

TEST(LauncherRemovedWithNothingOfItLeftIsDone)
{
    TestConsole alone;
    alone.Put(kLauncherPlace.bundled, "plugin", kWritten);
    alone.MakeDirectories(kLauncherData);
    CHECK(SetUpLauncher(alone, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    CHECK(RemoveLauncher(alone, kLauncherPlace));

    const bool removedAgain = RemoveLauncher(alone, kLauncherPlace);

    CHECK(removedAgain);
}

TEST(LauncherStaysWhenItsBootListCannotBeWritten)
{
    TestConsole stuck;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    stuck.Put(kLauncherPlace.bundled, "plugin", kWritten);
    stuck.MakeDirectories(kLauncherData);
    stuck.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(stuck, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    stuck.FailWritesIn("/dev_hdd0/boot_plugins.txt", 0);

    const bool removed = RemoveLauncher(stuck, kLauncherPlace);

    CHECK(!removed);
    CHECK_EQUAL(webman + kLauncherLine, stuck.Content(kLauncherPlace.bootList));
}

TEST(TheLauncherIsInPlaceOnlyWithItsFileAndItsBootLine)
{
    TestConsole console;
    CHECK(!LauncherInPlace(console, kLauncherPlace));
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    CHECK(!LauncherInPlace(console, kLauncherPlace));
    console.Put(kLauncherPlace.bootList, "/dev_hdd0/plugins/webftp_server.sprx\r\n", kWritten);
    CHECK(!LauncherInPlace(console, kLauncherPlace));
    console.Put(kLauncherPlace.bootList, kLauncherPlace.bundled + "\n", kWritten);
    CHECK(LauncherInPlace(console, kLauncherPlace));
    console.Remove(kLauncherPlace.bundled);
    CHECK(!LauncherInPlace(console, kLauncherPlace));
}
