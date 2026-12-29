// SPDX-License-Identifier: GPL-3.0-or-later
// The user's save through the system's save API, on the PC: the steps the store hands the API, run
// by the tests' own (FakeSaveApi.h).
#include "Check.h"
#include "FakeSaveApi.h"
#include "TestConsole.h"

#include "console/ConsoleSaveStore.h"

#include <map>
#include <string>
#include <vector>

namespace
{
/** A store whose icon is a file of the console's scratch directory. */
struct IconStore
{
    IconStore() : icon(console.Scratch() + "/ICON0.PNG"), store(icon)
    {
        fakeSaveApi.Reset();
        console.Write(icon, "icon");
    }

    TestConsole console;
    const std::string icon;
    ConsoleSaveStore store;
};

const std::vector<std::string> kNoRemoves;
} // namespace

TEST(TheSaveStoreWritesTheIconFirstOnlyWhileTheSaveLacksIt)
{
    IconStore made;
    std::map<std::string, SaveFile> files;
    CHECK(made.store.Load(files) == SaveLoad::Missing);
    CHECK(made.store.Store({{"CONFIG.DAT", "sign-in", SaveFileKind::Protected},
                            {"MENU.XML", "menu", SaveFileKind::Plain}},
                           kNoRemoves));
    CHECK(fakeSaveApi.steps ==
          (std::vector<std::string>{"write ICON0.PNG", "write CONFIG.DAT", "write MENU.XML"}));
    CHECK(fakeSaveApi.files["ICON0.PNG"].type == SYS_SAVE_FILETYPE_CONTENT_ICON0);
    CHECK(fakeSaveApi.files["CONFIG.DAT"].type == SYS_SAVE_FILETYPE_PROTECTED_FILE);
    CHECK(fakeSaveApi.files["MENU.XML"].type == SYS_SAVE_FILETYPE_STANDARD_FILE);
    CHECK_EQUAL(std::string("Cloud Save Utility"), fakeSaveApi.title);
    fakeSaveApi.steps.clear();
    CHECK(made.store.Store({{"MENU.XML", "other", SaveFileKind::Plain}}, kNoRemoves));
    CHECK(fakeSaveApi.steps == std::vector<std::string>{"write MENU.XML"});
    // A load reads the app's files, not the icon.
    CHECK(made.store.Load(files) == SaveLoad::Loaded);
    CHECK(files.size() == 2 && files["CONFIG.DAT"].content == "sign-in" &&
          files["CONFIG.DAT"].kind == SaveFileKind::Protected &&
          files["MENU.XML"].content == "other");
}

TEST(TheSaveStoreDeletesOnlyFilesTheSaveHas)
{
    IconStore made;
    CHECK(made.store.Store({{"MENU.XML", "menu", SaveFileKind::Plain}}, kNoRemoves));
    fakeSaveApi.steps.clear();
    CHECK(made.store.Store({}, {"GONE.XML", "MENU.XML"}));
    CHECK(fakeSaveApi.steps == std::vector<std::string>{"delete MENU.XML"});
}

TEST(TheSaveStoreMakesABrokenSaveAnew)
{
    IconStore made;
    CHECK(made.store.Store({{"MENU.XML", "menu", SaveFileKind::Plain}}, kNoRemoves));
    fakeSaveApi.broken = true;
    std::map<std::string, SaveFile> files;
    CHECK(made.store.Load(files) == SaveLoad::Broken && files.empty());
    fakeSaveApi.steps.clear();
    // The save made anew holds none of its files, so none is deleted; the icon is written again.
    CHECK(made.store.Store({{"CONFIG.DAT", "sign-in", SaveFileKind::Protected}}, {"MENU.XML"}));
    CHECK(fakeSaveApi.recreated);
    CHECK(fakeSaveApi.steps == (std::vector<std::string>{"write ICON0.PNG", "write CONFIG.DAT"}));
    // Once made, the next store keeps what the save has.
    CHECK(made.store.Store({{"MENU.XML", "menu", SaveFileKind::Plain}}, kNoRemoves));
    CHECK(!fakeSaveApi.recreated);
}

TEST(TheSaveStoreRefusesASaveItCannotListWhole)
{
    IconStore made;
    CHECK(made.store.Store({{"MENU.XML", "menu", SaveFileKind::Plain}}, kNoRemoves));
    // More files than the store's list holds, as no save of the app's has.
    for (int i = 0; i < 70; ++i)
    {
        fakeSaveApi.files["F" + std::to_string(i) + ".XML"] =
            FakeSaveApi::File{"x", SYS_SAVE_FILETYPE_STANDARD_FILE};
    }
    std::map<std::string, SaveFile> files;
    CHECK(made.store.Load(files) == SaveLoad::Unknown && files.empty());
    fakeSaveApi.steps.clear();
    CHECK(!made.store.Store({{"MENU.XML", "other", SaveFileKind::Plain}}, {"F1.XML"}));
    CHECK(fakeSaveApi.steps.empty());
}
