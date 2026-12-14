// SPDX-License-Identifier: GPL-3.0-or-later
// The user's own save of the app's: what it stages and commits, the sign-in and the lists it keeps,
// and the lists and scripts written into the game data beside it.
#include "Check.h"
#include "FolderSaveStore.h"
#include "TestConsole.h"
#include "XmbFixtures.h"

#include "app/Config.h"
#include "app/UserSignIn.h"
#include "sync/UserSave.h"
#include "xmb/XmbLists.h"
#include "xmb/XmbScripts.h"
#include "xmb/XmbWrite.h"
#include "csu_paths.h"

#include <algorithm>
#include <ctime>
#include <string>
#include <vector>

namespace
{
/** When the files a test finds already were last written. */
const std::time_t kOlder = std::time(nullptr) - 3600;
} // namespace

TEST(TheUserSaveStagesWritesAndDeletesAndCommitsThemInOneWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    // A user who never signed in has no save.
    CHECK(save.Load() == SaveLoad::Missing);
    CHECK(save.Names().empty());
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    save.Write("MENU.XML", "menu", SaveFileKind::Plain);
    std::string content;
    CHECK(save.Read("MENU.XML", content) && content == "menu");
    CHECK_EQUAL(0, store.stores);
    CHECK(save.Commit());
    CHECK_EQUAL(1, store.stores);
    CHECK(store.kinds["STATE.DAT"] == SaveFileKind::Protected);
    CHECK(store.kinds["MENU.XML"] == SaveFileKind::Plain);
    // Nothing staged, or a file written as it is, is no write.
    save.Write("MENU.XML", "menu", SaveFileKind::Plain);
    save.Remove("GONE.XML");
    CHECK(save.Commit());
    CHECK_EQUAL(1, store.stores);
    // A file written, then deleted, is only deleted.
    save.Write("MENU.XML", "other", SaveFileKind::Plain);
    save.Remove("MENU.XML");
    CHECK(save.Commit());
    CHECK_EQUAL(2, store.stores);
    UserSave again(store);
    CHECK(again.Load() == SaveLoad::Loaded);
    CHECK(again.Names() == std::vector<std::string>{"STATE.DAT"});
}

TEST(TheUserSaveKeepsStagedWhatItCouldNotWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    store.failing = true;
    CHECK(!save.Commit());
    store.failing = false;
    CHECK(save.Commit());
    UserSave again(store);
    std::string content;
    CHECK(again.Load() == SaveLoad::Loaded && again.Read("STATE.DAT", content) &&
          content == "state");
}

TEST(TheSignInIsKeptProtectedInTheUsersSaveAndGoesWithTheListsAtTheSignOut)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    Config config;
    CHECK(!LoadConfig(save, config));
    config.refreshToken = "token";
    SaveConfig(save, config);
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    WriteUserXmbLists(save, MakeXmbLists(kXmbPlace, true, true, "", {}, kNewestByTitle));
    CHECK(save.Commit());
    CHECK(store.kinds[configFile] == SaveFileKind::Protected);
    UserSave loaded(store);
    loaded.Load();
    Config read;
    CHECK(LoadConfig(loaded, read) && read.refreshToken == "token");
    // The sign-out deletes the sign-in and the lists in one write; the sync state stays.
    const int stores = store.stores;
    SaveConfig(loaded, Config());
    RemoveUserXmbLists(loaded);
    CHECK(loaded.Commit());
    CHECK_EQUAL(stores + 1, store.stores);
    CHECK(console.List(SaveFolder(console)) == std::vector<std::string>{"STATE.DAT"});
}

TEST(ASignInKeptWithTheBackupFolderIdStillLoads)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    save.Write(configFile, "{\"refresh_token\":\"token\",\"root_id\":\"folder\"}",
               SaveFileKind::Protected);
    CHECK(save.Commit());
    UserSave loaded(store);
    loaded.Load();
    Config read;
    CHECK(LoadConfig(loaded, read) && read.refreshToken == "token");
}

TEST(UserListsGoIntoTheUsersSaveAndOlderOnesLeaveItInTheSameWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    save.Write("M_OT.XML", "a view no longer offered", SaveFileKind::Plain);
    CHECK(save.Commit());
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    const int stores = store.stores;
    WriteUserXmbLists(save, lists);
    CHECK_EQUAL(stores, store.stores);
    CHECK(save.Commit());
    CHECK_EQUAL(stores + 1, store.stores);
    std::vector<std::string> expected{"STATE.DAT"};
    for (const XmbFile &file : lists.files)
    {
        expected.push_back(file.name);
        CHECK(store.kinds[file.name] == SaveFileKind::Plain);
        CHECK_EQUAL(file.content, console.Content(SaveFolder(console) + "/" + file.name));
    }
    std::vector<std::string> present = console.List(SaveFolder(console));
    std::sort(present.begin(), present.end());
    std::sort(expected.begin(), expected.end());
    CHECK(present == expected);
}

TEST(SignedOutListsAndTheFolderRowsFileGoToTheGameData)
{
    TestConsole console;
    CHECK(WriteXmbLists(console, kSignedOutPlace,
                        MakeXmbLists(kSignedOutPlace, false, true, "", {}, kNewestByTitle)));
    const std::string menu = console.Content(kSignedOutPlace.directory + xmbMenuFile);
    CHECK(menu.find("msg_signin") != std::string::npos);
    CHECK(menu.find("msg_signout") == std::string::npos);
    // Every list folder's path is as long, as the launcher plugin knows list folders by it.
    CHECK_EQUAL(kXmbPlace.directory.size(), kSignedOutPlace.directory.size());
    CHECK_EQUAL(std::size_t(CSU_LIST_FOLDER_LENGTH), kSignedOutPlace.directory.size());
    CHECK(WriteXmbFolder(console, kSignedOutPlace, CSU_CURRENT_DIR));
    const std::string folder = console.Content(kXmbPlace.sharedDirectory + xmbFolderFile);
    // The folder opens the menu where Cobra maps the logged-in user's lists or the signed-out ones.
    CHECK(folder.find("src=\"xmb://localhost/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/current/"
                      "MENU.XML#csu_menu_view\"") != std::string::npos);
    CHECK(folder.find("<String>Cloud Save Utility</String>") != std::string::npos);
    CHECK(TableHasIcon(folder, "csu_folder", kXmbPlace.folderIcon));
    // The account shows under the sign-out row: the folder row tells none.
    CHECK(folder.find("<Pair key=\"info") == std::string::npos);
    // The same file for every set of lists: the map tells which.
    CHECK_EQUAL(XmbFolderFile(kXmbPlace, CSU_CURRENT_DIR), folder);
    // Without Cobra, the set's own folder.
    CHECK(XmbFolderFile(kXmbPlace, kSignedOutPlace.directory)
              .find("src=\"xmb://localhost/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/signout/"
                    "MENU.XML#csu_menu_view\"") != std::string::npos);
}

TEST(EveryRunWritesEveryRowsScriptAndDeletesOnlyOthers)
{
    TestConsole console;
    const std::string scripts = kXmbPlace.scriptDirectory;
    console.Put(scripts + "csu_save_0.bat", "a row of older lists", kOlder);
    console.Put(scripts + "csu_sync.bat", "an older script", kOlder);
    CHECK(WriteXmbScripts(console, kXmbPlace));
    std::vector<std::string> present = console.List(scripts);
    std::sort(present.begin(), present.end());
    CHECK(present == (std::vector<std::string>{"csu_signin.bat", "csu_signout.bat", "csu_sync.bat",
                                               "csu_uninstall.bat"}));
    for (const XmbScript &script : XmbScripts())
    {
        CHECK_EQUAL(XmbScriptText(kXmbPlace, script),
                    console.Content(scripts + script.key + xmbScriptSuffix));
    }
}

TEST(AUserSavesFileWrittenAsItIsButOfAnotherKindIsAChange)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    save.Write("STATE.DAT", "state", SaveFileKind::Plain);
    CHECK(save.Commit());
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    CHECK(save.Commit());
    CHECK_EQUAL(2, store.stores);
    CHECK(store.kinds["STATE.DAT"] == SaveFileKind::Protected);
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    CHECK(save.Commit());
    CHECK_EQUAL(2, store.stores);
}

TEST(ASaveThatCouldNotBeReadCountsAsSignedOutAndTakesNoWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    Config config;
    KeepSignIn(save, config, "token");
    CHECK(save.Commit());
    const int stores = store.stores;
    // A failure the system does not call a broken save, as of the disk: the sign-in it may hold
    // is not this run's, and nothing of the run is written over it.
    store.loadFails = SaveLoad::Unknown;
    UserSave unread(store);
    CHECK(unread.Load() == SaveLoad::Unknown);
    Config none;
    CHECK(!LoadConfig(unread, none) && none.refreshToken.empty());
    unread.Write("STATE.DAT", "state", SaveFileKind::Protected);
    CHECK(!unread.Commit());
    Config other;
    KeepSignIn(unread, other, "other");
    CHECK(!unread.Commit());
    CHECK_EQUAL(stores, store.stores);
    CHECK(console.List(SaveFolder(console)) == std::vector<std::string>{configFile});
    // A broken one is signed out too, and the next write makes it anew.
    store.loadFails = SaveLoad::Broken;
    UserSave broken(store);
    CHECK(broken.Load() == SaveLoad::Broken && broken.Names().empty());
    KeepSignIn(broken, none, "other");
    CHECK(broken.Commit());
    CHECK_EQUAL(stores + 1, store.stores);
}

TEST(ASignInIsStagedAndGoesWithTheListsInOneWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    Config config;
    KeepSignIn(save, config, "token");
    CHECK(config.refreshToken == "token");
    CHECK_EQUAL(0, store.stores);
    WriteUserXmbLists(save, MakeXmbLists(kXmbPlace, true, true, "", {}, kNewestByTitle));
    CHECK(save.Commit());
    CHECK_EQUAL(1, store.stores);
    UserSave loaded(store);
    loaded.Load();
    Config read;
    CHECK(LoadConfig(loaded, read) && read.refreshToken == "token");
    std::string menu;
    CHECK(loaded.Read(xmbMenuFile, menu) && !menu.empty());
}

TEST(ASignInTheSaveCannotKeepStaysStagedForTheNextWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    Config config;
    KeepSignIn(save, config, "token");
    store.failing = true;
    CHECK(!save.Commit());
    CHECK(console.List(SaveFolder(console)).empty());
    store.failing = false;
    CHECK(save.Commit());
    UserSave loaded(store);
    loaded.Load();
    Config read;
    CHECK(LoadConfig(loaded, read) && read.refreshToken == "token");
}

TEST(ASignOutTheSaveCannotKeepLeavesTheSaveAndTheSignInAsTheyWere)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    Config config;
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    KeepSignIn(save, config, "token");
    WriteUserXmbLists(save, MakeXmbLists(kXmbPlace, true, true, "", {}, kNewestByTitle));
    CHECK(save.Commit());
    const std::vector<std::string> kept = console.List(SaveFolder(console));
    store.failing = true;
    CHECK(!ForgetSignIn(save, config));
    Config read;
    CHECK(config.refreshToken == "token" && LoadConfig(save, read) && read.refreshToken == "token");
    store.failing = false;
    // Nothing of it is left staged for a later write to keep.
    const int stores = store.stores;
    CHECK(save.Commit());
    CHECK_EQUAL(stores, store.stores);
    CHECK(console.List(SaveFolder(console)) == kept);
    // The sign-out is one write of its own.
    CHECK(ForgetSignIn(save, config) && config.refreshToken.empty());
    CHECK_EQUAL(stores + 1, store.stores);
    CHECK(console.List(SaveFolder(console)) == std::vector<std::string>{"STATE.DAT"});
}
