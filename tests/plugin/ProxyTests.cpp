// SPDX-License-Identifier: GPL-3.0-or-later
// The proxy the XMB's rows run through without webMAN MOD: the scripts the app writes, as the
// proxy runs them, and when the launcher puts the proxy in idle_plugin's place.
#include "../Check.h"
#include "ConsoleFiles.h"
#include "Stubs.h"

#include "app/XmbLists.h"

extern "C"
{
#include "csu_file.h"
#include "csu_paths.h"
#include "list_files.h"
#include "proxy_forward_rule.h"
#include "proxy_map_rule.h"
#include "xmb_script.h"
}

#include <filesystem>
#include <string>

namespace
{
const XmbPlace kPlace{kLists,
                      CSU_LIST_DIR,
                      CSU_SCRIPT_DIR,
                      CSU_ACTION_FILE,
                      CSU_LAUNCH_REQUEST,
                      CSU_DATA_DIR "c.png",
                      CSU_DATA_DIR "f.png",
                      CSU_VIEW_FILE};
const xmb_script_files kFiles{csu_remove_file, csu_append_line};

/** The console's files with the app's game data, where the action file goes. */
struct AppFiles : ConsoleFiles
{
    AppFiles()
    {
        std::filesystem::create_directories(root + CSU_DATA_DIR);
    }
};

/** The script a row's action names, as the proxy finds it; empty for none. */
std::string ScriptPath(const std::string &action)
{
    const char *path = xmb_script_path(action.c_str());
    return path != nullptr ? path : "";
}
} // namespace

TEST(EveryRowScriptTheAppWritesLeavesItsActionAndTheLaunchRequestThroughTheProxy)
{
    CHECK(!XmbScripts().empty());
    for (const XmbScript &script : XmbScripts())
    {
        const AppFiles files;
        files.Put(CSU_ACTION_FILE, "an old action\n");

        const int run = xmb_script_run(XmbScriptText(kPlace, script).c_str(), &kFiles);

        CHECK(run);
        CHECK_EQUAL(script.action + "\n", files.Get(CSU_ACTION_FILE));
        CHECK_EQUAL(std::string("launch\n"), files.Get(CSU_LAUNCH_REQUEST));
        CHECK(files.LeftNothing());
    }
}

TEST(EveryRowActionTheAppWritesNamesItsScriptForTheProxy)
{
    // Signed in or out, the menus' rows run every script there is.
    std::string menu;
    for (const bool signedIn : {true, false})
    {
        for (const XmbFile &file : MakeXmbLists(kPlace, signedIn, true, "", {}, XmbView{}).files)
        {
            menu += file.name == xmbMenuFile ? file.content : "";
        }
    }
    for (const XmbScript &script : XmbScripts())
    {
        const std::string path = std::string(CSU_SCRIPT_DIR) + script.key + xmbScriptSuffix;
        const std::string action = XMB_SCRIPT_ACTION_PREFIX + path;

        CHECK(menu.find("<String>" + action + "</String>") != std::string::npos);
        CHECK_EQUAL(path, ScriptPath(action));
    }
}

TEST(TheProxyTakesAScriptOfTheAppsFromItsFolder)
{
    const std::string scripts = CSU_SCRIPT_DIR;

    const std::string path = ScriptPath("/play.ps3" + scripts + "a.bat");

    CHECK_EQUAL(scripts + "a.bat", path);
}

TEST(TheProxyTakesNoActionOfWebmans)
{
    const std::string path = ScriptPath("/mount.ps3/dev_hdd0/GAMES/A");

    CHECK_EQUAL(std::string(), path);
}

TEST(TheProxyTakesNoScriptOutsideTheAppsFolder)
{
    const std::string path = ScriptPath("/play.ps3/dev_hdd0/tmp/other.bat");

    CHECK_EQUAL(std::string(), path);
}

TEST(TheProxyTakesNoScriptInAFolderBelowTheAppsOne)
{
    const std::string path = ScriptPath("/play.ps3" CSU_SCRIPT_DIR "sub/a.bat");

    CHECK_EQUAL(std::string(), path);
}

TEST(TheProxyTakesNoFileOfTheAppsFolderButItsScripts)
{
    const std::string path = ScriptPath("/play.ps3" CSU_SCRIPT_DIR "a.txt");

    CHECK_EQUAL(std::string(), path);
}

TEST(TheProxyTakesNoScriptWithoutAName)
{
    const std::string path = ScriptPath("/play.ps3" CSU_SCRIPT_DIR CSU_SCRIPT_SUFFIX);

    CHECK_EQUAL(std::string(), path);
}

TEST(TheProxyTakesNotTheAppsFolderItself)
{
    const std::string path = ScriptPath("/play.ps3" CSU_SCRIPT_DIR);

    CHECK_EQUAL(std::string(), path);
}

TEST(AScriptThatDeletesAFileNotTheAppsIsRefusedAndTheFileStays)
{
    const AppFiles files;
    files.Put("/dev_hdd0/tmp/other", "kept");

    const int run = xmb_script_run("del /dev_hdd0/tmp/other\n", &kFiles);

    CHECK(!run);
    CHECK(files.Has("/dev_hdd0/tmp/other"));
}

TEST(AScriptThatLogsToAFileNotTheAppsIsRefusedAndWritesNothing)
{
    const AppFiles files;

    const int run = xmb_script_run("logfile /dev_hdd0/tmp/other\nlog text\n", &kFiles);

    CHECK(!run);
    CHECK(!files.Has("/dev_hdd0/tmp/other"));
}

TEST(AScriptStopsAtACommandTheAppsScriptsDoNotUse)
{
    const AppFiles files;
    const std::string script =
        "copy /dev_hdd0/a=/dev_hdd0/b\nlogfile " CSU_LAUNCH_REQUEST "\nlog launch\n";

    const int run = xmb_script_run(script.c_str(), &kFiles);

    CHECK(!run);
    CHECK(!files.Has(CSU_LAUNCH_REQUEST));
}

TEST(ALogBeforeAnyLogfileIsRefused)
{
    const AppFiles files;

    const int run = xmb_script_run("log launch\n", &kFiles);

    CHECK(!run);
}

TEST(AScriptLineTooLongForTheProxyIsRefused)
{
    const AppFiles files;
    const std::string script = "log " + std::string(300, 'a') + "\n";

    const int run = xmb_script_run(script.c_str(), &kFiles);

    CHECK(!run);
}

TEST(AScriptWithWindowsLineEndsAndBlankLinesRuns)
{
    const AppFiles files;
    const std::string script = "\r\nlogfile " CSU_LAUNCH_REQUEST "\r\n\r\nlog launch\r\n";

    const int run = xmb_script_run(script.c_str(), &kFiles);

    CHECK(run);
    CHECK_EQUAL(std::string("launch\n"), files.Get(CSU_LAUNCH_REQUEST));
}

namespace
{
// What the launcher sees of webMAN MOD and the app in a round.
const int kNoWebman = 0;
const int kWebman = 1;
const int kNoWebmanProxy = 0;
const int kWebmanProxy = 1;
const int kAppDeleted = 0;
const int kApp = 1;

// webMAN's slot, its server and where the user is, as the launcher asks them.
const int kOutOfSlot = 0;
const int kInSlot = 1;
const enum user_place kElsewhere = USER_PLACE_ELSEWHERE;
const enum user_place kOnAppList = USER_PLACE_APP_LIST;
const enum user_place kUnknown = USER_PLACE_UNKNOWN;
int serverAnswers = 0;
int serverAsked = 0;

int AskServer()
{
    ++serverAsked;
    return serverAnswers;
}

/** A server that answers or not, not asked yet. */
void ServerAnswering(int answers)
{
    serverAnswers = answers;
    serverAsked = 0;
}
} // namespace

TEST(WebmanOutOfItsSlotDoesNotRunAndItsServerIsNotAsked)
{
    ServerAnswering(1);
    webman_answer last = {};

    const int runs = proxy_map_webman_runs(kOutOfSlot, kOnAppList, &last, AskServer);

    CHECK(!runs);
    CHECK_EQUAL(0, serverAsked);
}

TEST(AWebmanThatAnsweredDoesNotRunOnceOutOfItsSlot)
{
    ServerAnswering(1);
    webman_answer last = {};
    proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);

    const int runs = proxy_map_webman_runs(kOutOfSlot, kOnAppList, &last, AskServer);

    CHECK(!runs);
    CHECK_EQUAL(1, serverAsked);
}

TEST(WebmanInItsSlotRunsWhileTheUserIsElsewhereAndItsServerIsNotAsked)
{
    ServerAnswering(0);
    webman_answer last = {};

    const int runs = proxy_map_webman_runs(kInSlot, kElsewhere, &last, AskServer);

    CHECK(runs);
    CHECK_EQUAL(0, serverAsked);
}

TEST(WebmanRunsWhenItsServerAnswersAsTheUserComesOntoTheAppsLists)
{
    ServerAnswering(1);
    webman_answer last = {};

    const int runs = proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);

    CHECK(runs);
    CHECK_EQUAL(1, serverAsked);
}

TEST(AWebmanThatStoppedItselfDoesNotRunOnceTheUserComesOntoTheAppsLists)
{
    ServerAnswering(0);
    webman_answer last = {};

    const int runs = proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);

    CHECK(!runs);
}

TEST(WebmansServerIsAskedOnceWhileTheUserStaysOnTheAppsLists)
{
    ServerAnswering(0);
    webman_answer last = {};
    proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);

    const int runs = proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);

    CHECK(!runs);
    CHECK_EQUAL(1, serverAsked);
}

TEST(AStoppedWebmanStaysStoppedWhileTheUserIsElsewhere)
{
    ServerAnswering(0);
    webman_answer last = {};
    proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);

    const int runs = proxy_map_webman_runs(kInSlot, kElsewhere, &last, AskServer);

    CHECK(!runs);
    CHECK_EQUAL(1, serverAsked);
}

TEST(WebmansServerIsAskedAgainOnceTheUserComesBackOntoTheAppsLists)
{
    ServerAnswering(0);
    webman_answer last = {};
    proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);
    proxy_map_webman_runs(kInSlot, kElsewhere, &last, AskServer);
    serverAnswers = 1;

    const int runs = proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);

    CHECK(runs);
    CHECK_EQUAL(2, serverAsked);
}

TEST(AnUnknownPlaceNeitherAsksWebmansServerNorForgetsItWasAsked)
{
    ServerAnswering(0);
    webman_answer last = {};
    proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);
    proxy_map_webman_runs(kInSlot, kUnknown, &last, AskServer);

    const int runs = proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);

    CHECK(!runs);
    CHECK_EQUAL(1, serverAsked);
}

TEST(AStoppedWebmanBackInItsSlotIsTakenToRunUntilAsked)
{
    ServerAnswering(0);
    webman_answer last = {};
    proxy_map_webman_runs(kInSlot, kOnAppList, &last, AskServer);
    proxy_map_webman_runs(kOutOfSlot, kElsewhere, &last, AskServer);

    const int runs = proxy_map_webman_runs(kInSlot, kElsewhere, &last, AskServer);

    CHECK(runs);
    CHECK_EQUAL(1, serverAsked);
}

TEST(EveryListOfTheAppsIsOneOfItsLists)
{
    const char *const names[] = {"MENU.XML",  "M_DT.XML",  "SAVES.XML",   "SA_TA.XML",
                                 "GAMES.XML", "GA_DT.XML", "SELECT_D.XML"};
    const char *const folders[] = {kLists, CSU_SIGNED_OUT_DIR,
                                   "/dev_hdd0/home/00000012/savedata/" CSU_USER_SAVE_FOLDER "/"};
    int lists = 0;

    for (const char *folder : folders)
    {
        for (const char *name : names)
        {
            const std::string url = std::string("xmb://localhost") + folder + name + "#v";
            lists += list_file_is_apps(url.c_str());
        }
    }
    lists += list_file_is_apps("xmb://localhost" CSU_FOLDER_LIST);

    CHECK_EQUAL(static_cast<int>(sizeof names / sizeof names[0] * 3 + 1), lists);
}

TEST(AListElsewhereIsNoneOfTheAppsLists)
{
    const char *const urls[] = {
        // Another file of the shared folder, a user's other save, a home folder of other digits.
        "xmb://localhost" CSU_LIST_DIR "MENU.XML#v",
        "xmb://localhost/dev_hdd0/home/00000001/savedata/BLES00001-SAVE/MENU.XML#v",
        "xmb://localhost/dev_hdd0/home/0000001/savedata/" CSU_USER_SAVE_FOLDER "/MENU.XML#v",
        "xmb://localhost/dev_hdd0/home/0000000a/savedata/" CSU_USER_SAVE_FOLDER "/MENU.XML#v",
        "xmb://localhost/dev_hdd0/home/00000001/savedata/",
        "/dev_hdd0/home/00000001/savedata/" CSU_USER_SAVE_FOLDER "/MENU.XML"};
    int lists = 0;

    for (const char *url : urls)
    {
        lists += list_file_is_apps(url);
    }

    CHECK_EQUAL(0, lists);
}

TEST(AListOfWebmansIsNoneOfTheAppsLists)
{
    const int webman =
        list_file_is_apps("xmb://localhost/dev_hdd0/xmlhost/game_plugin/mygames.xml#seg_mygames");

    CHECK(!webman);
}

TEST(WithoutWebmanTheLauncherMapsTheProxy)
{
    int mapped = 0;

    const enum proxy_map_step step = proxy_map_next(kNoWebman, kWebmanProxy, kApp, &mapped);

    CHECK_EQUAL(PROXY_MAP_SET, step);
    CHECK(mapped);
}

TEST(WithoutWebmanTheLauncherLeavesItsMappingAsItIs)
{
    int mapped = 1;

    const enum proxy_map_step step = proxy_map_next(kNoWebman, kWebmanProxy, kApp, &mapped);

    CHECK_EQUAL(PROXY_MAP_KEEP, step);
}

TEST(WhileWebmanRunsWithItsProxyTheLauncherLeavesIdlePluginToIt)
{
    int mapped = 0;

    const enum proxy_map_step step = proxy_map_next(kWebman, kWebmanProxy, kApp, &mapped);

    CHECK_EQUAL(PROXY_MAP_KEEP, step);
    CHECK(!mapped);
}

TEST(OnceWebmanWentTheLauncherMapsTheProxyAgain)
{
    int mapped = 0;
    proxy_map_next(kWebman, kWebmanProxy, kApp, &mapped);

    const enum proxy_map_step step = proxy_map_next(kNoWebman, kWebmanProxy, kApp, &mapped);

    CHECK_EQUAL(PROXY_MAP_SET, step);
}

TEST(WhileWebmanRunsWithoutItsProxyTheLauncherMapsTheProxyEveryRound)
{
    // webMAN maps the place to nothing as it refreshes, with no round of the launcher's told.
    int mapped = 1;

    const enum proxy_map_step step = proxy_map_next(kWebman, kNoWebmanProxy, kApp, &mapped);

    CHECK_EQUAL(PROXY_MAP_RENEW, step);
    CHECK(mapped);
}

TEST(WithTheAppDeletedTheLauncherTakesItsMappingBack)
{
    int mapped = 1;

    const enum proxy_map_step step = proxy_map_next(kNoWebman, kWebmanProxy, kAppDeleted, &mapped);

    CHECK_EQUAL(PROXY_MAP_CLEAR, step);
    CHECK(!mapped);
}

TEST(WithTheAppDeletedAndNoMappingTheLauncherLeavesIdlePlugin)
{
    int mapped = 0;

    const enum proxy_map_step step = proxy_map_next(kNoWebman, kWebmanProxy, kAppDeleted, &mapped);

    CHECK_EQUAL(PROXY_MAP_KEEP, step);
}

TEST(TheTeardownTakesTheLaunchersOwnMappingBack)
{
    int mapped = 1;

    const enum proxy_map_step step = proxy_map_teardown(&mapped);

    CHECK_EQUAL(PROXY_MAP_CLEAR, step);
    CHECK(!mapped);
}

TEST(TheTeardownLeavesAMappingNotTheLaunchersOwn)
{
    int mapped = 0;

    const enum proxy_map_step step = proxy_map_teardown(&mapped);

    CHECK_EQUAL(PROXY_MAP_KEEP, step);
}

TEST(WhileWebmanRunsWithItsProxyAndTheAppIsDeletedTheLauncherLeavesIdlePluginToWebman)
{
    int mapped = 0;

    const enum proxy_map_step step = proxy_map_next(kWebman, kWebmanProxy, kAppDeleted, &mapped);

    CHECK_EQUAL(PROXY_MAP_KEEP, step);
    CHECK(!mapped);
}

TEST(AProxyOfWebmansThatCameWhileTheAppsHeldThePlaceGetsItAtOnce)
{
    int mapped = 1;

    const enum proxy_map_step step = proxy_map_next(kWebman, kWebmanProxy, kApp, &mapped);

    CHECK_EQUAL(PROXY_MAP_WEBMAN, step);
    CHECK(!mapped);
}

namespace
{
// What the launcher sees of webMAN's proxy's view in a round.
const proxy_forward_seen kWantedNotLoaded = {1, 0, 0};
const proxy_forward_seen kWantedLoading = {1, 0, 1};
const proxy_forward_seen kWantedLoaded = {1, 1, 0};
const proxy_forward_seen kUnwantedNotLoaded = {0, 0, 0};
const proxy_forward_seen kUnwantedLoading = {0, 0, 1};
const proxy_forward_seen kUnwantedLoaded = {0, 1, 0};
} // namespace

TEST(WhileTheProxyHoldsThePlaceWebmansProxyIsLoaded)
{
    enum proxy_forward_state state = PROXY_FORWARD_NONE;

    const enum proxy_forward_step step = proxy_forward_next(&kWantedNotLoaded, &state);

    CHECK_EQUAL(PROXY_FORWARD_LOAD, step);
    CHECK_EQUAL(PROXY_FORWARD_LOADING, state);
}

TEST(AWebmanProxyLoadUnderWayIsNotAskedForAgain)
{
    enum proxy_forward_state state = PROXY_FORWARD_LOADING;

    const enum proxy_forward_step step = proxy_forward_next(&kWantedLoading, &state);

    CHECK_EQUAL(PROXY_FORWARD_KEEP, step);
    CHECK_EQUAL(PROXY_FORWARD_LOADING, state);
}

TEST(AWebmanProxyWantedAnewWhileAnEarlierLoadIsUnderWayIsNotLoadedTwice)
{
    enum proxy_forward_state state = PROXY_FORWARD_LOADING;
    proxy_forward_next(&kUnwantedLoading, &state);

    const enum proxy_forward_step step = proxy_forward_next(&kWantedLoading, &state);

    CHECK_EQUAL(PROXY_FORWARD_KEEP, step);
}

TEST(AFailedWebmanProxyLoadIsNotAskedForAgainWhileStillWanted)
{
    enum proxy_forward_state state = PROXY_FORWARD_LOADING;

    const enum proxy_forward_step step = proxy_forward_next(&kWantedNotLoaded, &state);

    CHECK_EQUAL(PROXY_FORWARD_KEEP, step);
    CHECK_EQUAL(PROXY_FORWARD_FAILED, state);
}

TEST(AFailedWebmanProxyLoadIsAskedForAgainOnceWantedAnew)
{
    enum proxy_forward_state state = PROXY_FORWARD_FAILED;
    proxy_forward_next(&kUnwantedNotLoaded, &state);

    const enum proxy_forward_step step = proxy_forward_next(&kWantedNotLoaded, &state);

    CHECK_EQUAL(PROXY_FORWARD_LOAD, step);
}

TEST(ALoadedWebmanProxyIsKeptWhileWanted)
{
    enum proxy_forward_state state = PROXY_FORWARD_LOADING;

    const enum proxy_forward_step step = proxy_forward_next(&kWantedLoaded, &state);

    CHECK_EQUAL(PROXY_FORWARD_KEEP, step);
    CHECK_EQUAL(PROXY_FORWARD_UP, state);
}

TEST(AWebmanProxyUnloadedByAnotherIsLoadedAgainWhileWanted)
{
    enum proxy_forward_state state = PROXY_FORWARD_UP;

    const enum proxy_forward_step step = proxy_forward_next(&kWantedNotLoaded, &state);

    CHECK_EQUAL(PROXY_FORWARD_LOAD, step);
}

TEST(WebmansProxyIsUnloadedOnceNoLongerWanted)
{
    enum proxy_forward_state state = PROXY_FORWARD_UP;

    const enum proxy_forward_step step = proxy_forward_next(&kUnwantedLoaded, &state);

    CHECK_EQUAL(PROXY_FORWARD_UNLOAD, step);
    CHECK_EQUAL(PROXY_FORWARD_UNLOADING, state);
}

TEST(AWebmanProxyUnloadUnderWayIsNotAskedForAgain)
{
    enum proxy_forward_state state = PROXY_FORWARD_UNLOADING;

    const enum proxy_forward_step step = proxy_forward_next(&kUnwantedLoaded, &state);

    CHECK_EQUAL(PROXY_FORWARD_KEEP, step);
}

TEST(AWebmanProxyWantedWhileItsUnloadIsUnderWayIsLoadedOnceGone)
{
    enum proxy_forward_state state = PROXY_FORWARD_UNLOADING;
    proxy_forward_next(&kWantedLoaded, &state);

    const enum proxy_forward_step step = proxy_forward_next(&kWantedNotLoaded, &state);

    CHECK_EQUAL(PROXY_FORWARD_LOAD, step);
}

TEST(AWebmanProxyLoadedAfterItWasNoLongerWantedIsUnloaded)
{
    enum proxy_forward_state state = PROXY_FORWARD_LOADING;
    proxy_forward_next(&kUnwantedLoading, &state);

    const enum proxy_forward_step step = proxy_forward_next(&kUnwantedLoaded, &state);

    CHECK_EQUAL(PROXY_FORWARD_UNLOAD, step);
}

TEST(TheTeardownUnloadsALoadedWebmanProxy)
{
    enum proxy_forward_state state = PROXY_FORWARD_UP;

    const enum proxy_forward_step step = proxy_forward_teardown(1, &state);

    CHECK_EQUAL(PROXY_FORWARD_UNLOAD, step);
}

TEST(TheTeardownLeavesAWebmanProxyNotLoaded)
{
    enum proxy_forward_state state = PROXY_FORWARD_NONE;

    const enum proxy_forward_step step = proxy_forward_teardown(0, &state);

    CHECK_EQUAL(PROXY_FORWARD_KEEP, step);
}

TEST(TheTeardownDoesNotUnloadAWebmanProxyTwice)
{
    enum proxy_forward_state state = PROXY_FORWARD_UNLOADING;

    const enum proxy_forward_step step = proxy_forward_teardown(1, &state);

    CHECK_EQUAL(PROXY_FORWARD_KEEP, step);
}
