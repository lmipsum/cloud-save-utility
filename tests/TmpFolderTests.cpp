// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "TestConsole.h"

#include "app/TmpFolder.h"
#include "csu_paths.h"

#include <string>
#include <utility>
#include <vector>

TEST(EveryRequestAndStateIsInTheAppsOwnTmpFolder)
{
    const std::string folder = "/dev_hdd0/tmp/csu/";
    CHECK_EQUAL(folder, std::string(CSU_TMP_DIR));
    CHECK_EQUAL(folder, std::string(CSU_TMP_ROOT) + "/");
    // The folder is the app's: its files need no prefix of the app's.
    const std::vector<std::pair<const char *, const char *>> files{
        {CSU_LAUNCH_REQUEST, "launch"},         {CSU_NOTIFY_REQUEST, "notify"},
        {CSU_REGISTER_REQUEST, "register"},     {CSU_CANCEL_HINT_REQUEST, "cancel_hint"},
        {CSU_LAUNCHER_STATE, "launcher_state"}, {CSU_BATCH_OPEN, "batch_open"},
        {CSU_QUERY_OPEN, "query_open"},         {CSU_MENU_LOOK, "menu_look"},
        {CSU_PAD_STATE, "pad_state"},           {CSU_LAUNCHER_LOADED, "launcher_loaded"},
        {CSU_UNINSTALL_REQUEST, "uninstall"}};
    for (const auto &file : files)
    {
        CHECK_EQUAL(folder + file.second, std::string(file.first));
    }
}

TEST(TheAppMakesItsTmpFolderAndKeepsOneThatIsThere)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/tmp");
    CHECK(MakeTmpFolder(console));
    CHECK(console.List("/dev_hdd0/tmp") == std::vector<std::string>{"csu"});
    // The launcher made it first, and left a request in it.
    console.Put(CSU_REGISTER_REQUEST, "save\n", kWritten);
    CHECK(MakeTmpFolder(console));
    CHECK_EQUAL(std::string("save\n"), console.Content(CSU_REGISTER_REQUEST));
    // A request of the app's goes there.
    CHECK(console.Write(CSU_NOTIFY_REQUEST, "notice\n"));
}

TEST(WithoutItsTmpFolderTheAppsRequestFails)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/tmp");
    CHECK(!console.Write(CSU_LAUNCH_REQUEST, ""));
    CHECK(console.List("/dev_hdd0/tmp").empty());
    // Where the system's folder is missing, so is the app's.
    TestConsole bare;
    CHECK(!MakeTmpFolder(bare));
}

TEST(TheUninstallDeletesTheTmpFolderWholeAndNothingBeside)
{
    TestConsole console;
    console.Put(CSU_LAUNCH_REQUEST, "launch", kWritten);
    console.Put(CSU_TMP_DIR "batch_ended_1", "", kWritten);
    console.Put(CSU_TMP_DIR "folder/file", "", kWritten);
    // Others' files, one named as the app's folder starts.
    console.Put("/dev_hdd0/tmp/wm_request", "webMAN", kWritten);
    console.Put("/dev_hdd0/tmp/csu_launch", "", kWritten);
    console.Put("/dev_hdd0/tmp/csu2/launch", "", kWritten);
    CHECK(RemoveTmpFolder(console));
    CHECK(!console.Exists(CSU_TMP_ROOT));
    CHECK(console.List("/dev_hdd0/tmp") ==
          (std::vector<std::string>{"csu2", "csu_launch", "wm_request"}));
    CHECK(console.Exists("/dev_hdd0/tmp/csu2/launch"));
    // Gone already, as the launcher took it, it is no failure.
    CHECK(RemoveTmpFolder(console));
}
