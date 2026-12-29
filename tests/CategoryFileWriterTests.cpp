// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "TestConsole.h"
#include "XmbFixtures.h"

#include "console/WritableFlash.h"
#include "xmb/CategoryFileWriter.h"
#include "xmb/XmbCategory.h"
#include "xmb/XmbLists.h"
#include "csu_paths.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace
{
/** A writable flash in a test console: a root it gives, and how often it was opened and closed. */
class TestFlash : public WritableFlash
{
  public:
    explicit TestFlash(const std::string &root) : m_root(root) {}

    std::string Open() override
    {
        ++opened;
        return m_root;
    }

    void Close() override
    {
        ++closed;
    }

    int opened = 0;
    int closed = 0;

  private:
    std::string m_root;
};

const char kSystemCategory[] = "/dev_flash/vsh/resource/explore/xmb/category_game.xml";
const char kWritableCategory[] = "/dev_blind/vsh/resource/explore/xmb/category_game.xml";
const char kCategoryCopies[] = CSU_BACKUP_DIR;

/**
 * A console with the app installed whose flash shows the Game column's file to the system and
 * under a writable root.
 */
void PutCategory(TestConsole &console, const std::string &content)
{
    console.Put(kSystemCategory, content, kWritten);
    console.Put(kWritableCategory, content, kWritten);
    console.Put("/dev_hdd0/tmp/marker", "", kWritten);
    console.MakeDirectories(CSU_DATA_DIR);
    console.SetFreeBytes(1024 * 1024);
}

/**
 * Checks that an edit of the game column's file, refused once the flash was opened for it, leaves
 * the file and the flash as they were and keeps no copy.
 * @param failure makes the console fail one of the checks done with the flash open
 */
void CheckRefusedWithTheFlashOpen(const std::function<void(TestConsole &)> &failure)
{
    TestConsole console;
    PutCategory(console, GameColumn("\r\n"));
    failure(console);
    const std::string writable = console.Content(kWritableCategory);
    TestFlash flash("/dev_blind");

    const bool edited = EditCategoryFile(console, flash, InsertFolder, 0);

    CHECK(!edited);
    CHECK_EQUAL(1, flash.opened);
    CHECK_EQUAL(1, flash.closed);
    CHECK(!console.Exists(kCategoryCopies));
    CHECK_EQUAL(writable, console.Content(kWritableCategory));
    CHECK(console.List("/dev_blind/vsh/resource/explore/xmb") ==
          std::vector<std::string>{"category_game.xml"});
}
} // namespace

TEST(TheGameColumnsFileIsWrittenOnlyAfterEveryCheckAndACopy)
{
    const std::string original = GameColumn("\r\n");
    TestConsole console;
    PutCategory(console, original);
    TestFlash flash("/dev_blind");
    CHECK(EditCategoryFile(console, flash, InsertFolder, 1795953600));
    const std::string installed = console.Content(kWritableCategory);
    CHECK(RemoveXmbCategoryEntries(installed).content == original);
    CHECK_EQUAL(1, flash.opened);
    CHECK_EQUAL(1, flash.closed);
    // The file as it was is kept on the hard disk; nothing of the app's is left on the flash.
    CHECK(console.List(kCategoryCopies) ==
          std::vector<std::string>{"category_game.xml.20261129-120000"});
    CHECK_EQUAL(original, console.Content(std::string(kCategoryCopies) +
                                          "/category_game.xml.20261129-120000"));
    CHECK(console.List("/dev_blind/vsh/resource/explore/xmb") ==
          std::vector<std::string>{"category_game.xml"});
    // As the system shows it then, taking the folder out gives the file back byte for byte.
    console.Put(kSystemCategory, installed, kWritten);
    CHECK(EditCategoryFile(console, flash, RemoveXmbCategoryEntries, 1795953601));
    CHECK_EQUAL(original, console.Content(kWritableCategory));
    CHECK(console.List(kCategoryCopies).size() == 2);
}

TEST(TheGameColumnsFileWithNothingToChangeIsNotEvenOpened)
{
    TestConsole console;
    PutCategory(console, GameColumn("\r\n"));
    TestFlash flash("/dev_blind");

    const bool edited = EditCategoryFile(console, flash, RemoveXmbCategoryEntries, 0);

    CHECK(edited);
    CHECK_EQUAL(0, flash.opened);
    CHECK(!console.Exists(kCategoryCopies));
}

TEST(AGameColumnsFileTheAppDoesNotKnowIsRefusedWithTheFlashNotOpened)
{
    TestConsole console;
    PutCategory(console,
                WithAfter(GameColumn("\r\n"), "<XMBML version=\"1.0\">", "<!-- csu_root -->"));
    TestFlash flash("/dev_blind");

    const bool edited = EditCategoryFile(console, flash, InsertFolder, 0);

    CHECK(!edited);
    CHECK_EQUAL(0, flash.opened);
    CHECK(!console.Exists(kCategoryCopies));
}

TEST(TheGameColumnsFileIsLeftAloneWhenTheFlashCannotBeWritten)
{
    TestConsole console;
    PutCategory(console, GameColumn("\r\n"));
    TestFlash flash("");

    const bool edited = EditCategoryFile(console, flash, InsertFolder, 0);

    CHECK(!edited);
    CHECK(!console.Exists(kCategoryCopies));
}

TEST(TheGameColumnsFileIsLeftAloneWhenTheWritableRootShowsAnotherFile)
{
    CheckRefusedWithTheFlashOpen(
        [](TestConsole &console)
        { console.Put(kWritableCategory, GameColumn("\r\n") + " ", kWritten); });
}

TEST(TheGameColumnsFileIsLeftAloneWhenTheFlashHasTooLittleRoom)
{
    CheckRefusedWithTheFlashOpen([](TestConsole &console) { console.SetFreeBytes(64 * 1024); });
}

TEST(TheGameColumnsFileIsLeftAloneWhenTheFlashCannotTellItsRoom)
{
    CheckRefusedWithTheFlashOpen([](TestConsole &console) { console.ForgetFreeBytes(); });
}

TEST(TheGameColumnsFileIsLeftAloneWhenNoCopyOfItCanBeKept)
{
    const std::string original = GameColumn("\r\n");
    TestConsole console;
    PutCategory(console, original);
    console.FailWritesIn(kCategoryCopies, 0);
    TestFlash flash("/dev_blind");

    const bool edited = EditCategoryFile(console, flash, InsertFolder, 0);

    CHECK(!edited);
    CHECK_EQUAL(original, console.Content(kWritableCategory));
    CHECK(flash.closed == 1);
}
