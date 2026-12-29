// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "TestConsole.h"

#include "console/FileSafety.h"
#include "csu_paths.h"

#include <ctime>
#include <string>

TEST(AFileIsReplacedSafelyAndOnlyTheAppsLeftoversGo)
{
    TestConsole console;
    const std::string path = "/dev_flash/vsh/category_game.xml";
    console.Put(path, "old", kWritten);
    console.Put(path + ".bak", "another tool's", kWritten);
    CHECK(ReplaceSafely(console, path, "new"));
    CHECK_EQUAL(std::string("new"), console.Content(path));
    CHECK_EQUAL(std::string("old"), console.Content(path + ".csu.bak"));
    RemoveReplaceLeftovers(console, path);
    CHECK(!console.Exists(path + ".csu.bak"));
    CHECK(!console.Exists(path + ".csu.new"));
    CHECK_EQUAL(std::string("another tool's"), console.Content(path + ".bak"));
    // The new file cannot take the old one's place: the old one is put back.
    console.FailRenamesTo(path + ".csu.bak");
    CHECK(!ReplaceSafely(console, path, "newer"));
    CHECK_EQUAL(std::string("new"), console.Content(path));
    CHECK(!console.Exists(path + ".csu.new"));
    // Neither the new file nor the old one can take the name: the old one is written back.
    console.FailRenamesTo(path);
    CHECK(!ReplaceSafely(console, path, "newer"));
    console.FailRenamesTo(std::string());
    CHECK_EQUAL(std::string("new"), console.Content(path));
    // The new file cannot be written: the old one is not touched.
    console.FailWritesIn("/dev_flash", 0);
    CHECK(!ReplaceSafely(console, path, "newest"));
    CHECK(!console.Exists(path + ".csu.new"));
}

TEST(ACopyOfAFileIsKeptAndNeverOverwritten)
{
    TestConsole console;
    console.MakeDirectories(CSU_DATA_DIR);
    const std::string directory = CSU_BACKUP_DIR;
    // 2026-11-29 12:00:00 UTC.
    const std::time_t when = 1795953600;
    const std::string first = KeepCopy(console, directory, "category_game.xml", "one", when);
    CHECK_EQUAL(directory + "category_game.xml.20261129-120000", first);
    const std::string second = KeepCopy(console, directory, "category_game.xml", "two", when);
    CHECK_EQUAL(first + "-2", second);
    CHECK_EQUAL(std::string("one"), console.Content(first));
    CHECK_EQUAL(std::string("two"), console.Content(second));
    console.FailWritesIn(directory, 0);
    CHECK(KeepCopy(console, directory, "category_game.xml", "three", when).empty());
    CHECK(!console.Exists(first + "-3"));
}
