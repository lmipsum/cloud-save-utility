// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The launcher's start and stop on the PC: its module's start and stop as their event flag decides
 * them, the teardown that both its stop and the app's uninstall go through, and the look at the
 * tmp folder that answers a round's requests.
 */
#include "../Check.h"

extern "C"
{
#include "launcher_flag_rule.h"
#include "launcher_state.h"
#include "launcher_teardown.h"
#include "csu_plugin_paths.h"
#include "panel_stop_rule.h"
#include "round_files_rule.h"
#include "uninstall_watch.h"
}

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace
{
/** What a round sees when nothing holds the teardown. */
teardown_seen AllDone()
{
    return {0, 0, 1, 1};
}

/** One round at a time, a second apart. */
enum teardown_step Step(launcher_teardown &teardown, const teardown_seen &seen, std::uint64_t &now)
{
    now += 1000000;
    int slow = 0;
    return launcher_teardown_step(&teardown, &seen, now, &slow);
}
} // namespace

TEST(TheTeardownGoesThroughItsStepsInOrderOneARound)
{
    std::uint64_t now = 0;
    launcher_teardown teardown;
    launcher_teardown_start(&teardown, now);
    CHECK_EQUAL(int(TEARDOWN_MENU_SETTLE), int(teardown.step));
    const enum teardown_step order[] = {
        TEARDOWN_MENU_CLOSE, TEARDOWN_MENU_UNLOAD, TEARDOWN_MENU_GONE, TEARDOWN_HOOK,
        TEARDOWN_TIMERS,     TEARDOWN_HANDLERS,    TEARDOWN_DONE,      TEARDOWN_DONE};
    for (const enum teardown_step expected : order)
    {
        CHECK_EQUAL(int(expected), int(Step(teardown, AllDone(), now)));
    }
}

TEST(EachStepWaitsForWhatItNeeds)
{
    std::uint64_t now = 0;
    launcher_teardown teardown;
    launcher_teardown_start(&teardown, now);
    // A load of the menu's view under way: its handler has to run before the menu closes.
    teardown_seen seen = AllDone();
    seen.pending_handlers = 1;
    CHECK_EQUAL(int(TEARDOWN_MENU_SETTLE), int(Step(teardown, seen, now)));
    CHECK_EQUAL(int(TEARDOWN_MENU_CLOSE), int(Step(teardown, AllDone(), now)));
    CHECK_EQUAL(int(TEARDOWN_MENU_UNLOAD), int(Step(teardown, AllDone(), now)));
    CHECK_EQUAL(int(TEARDOWN_MENU_GONE), int(Step(teardown, AllDone(), now)));
    // The view is still there, or gone with its unload's handler still to run.
    seen = AllDone();
    seen.menu_loaded = 1;
    CHECK_EQUAL(int(TEARDOWN_MENU_GONE), int(Step(teardown, seen, now)));
    seen = AllDone();
    seen.pending_handlers = 1;
    CHECK_EQUAL(int(TEARDOWN_MENU_GONE), int(Step(teardown, seen, now)));
    CHECK_EQUAL(int(TEARDOWN_HOOK), int(Step(teardown, AllDone(), now)));
    // An Options menu over a hooked save keeps the hook until the user closes it.
    seen = AllDone();
    seen.hook_released = 0;
    CHECK_EQUAL(int(TEARDOWN_HOOK), int(Step(teardown, seen, now)));
    CHECK_EQUAL(int(TEARDOWN_TIMERS), int(Step(teardown, AllDone(), now)));
    seen = AllDone();
    seen.timers_gone = 0;
    CHECK_EQUAL(int(TEARDOWN_TIMERS), int(Step(teardown, seen, now)));
    CHECK_EQUAL(int(TEARDOWN_HANDLERS), int(Step(teardown, AllDone(), now)));
    seen = AllDone();
    seen.pending_handlers = 2;
    CHECK_EQUAL(int(TEARDOWN_HANDLERS), int(Step(teardown, seen, now)));
    CHECK_EQUAL(int(TEARDOWN_DONE), int(Step(teardown, AllDone(), now)));
}

TEST(ALongWaitIsReportedOnceAStepAndWaitedOn)
{
    launcher_teardown teardown;
    launcher_teardown_start(&teardown, 0);
    teardown_seen held = AllDone();
    held.hook_released = 0;
    int slow = 0;
    // The menu's steps pass at once, the hook holds.
    std::uint64_t now = 0;
    for (int round = 0; round < 4; ++round)
    {
        launcher_teardown_step(&teardown, &held, now, &slow);
        CHECK_EQUAL(0, slow);
    }
    CHECK_EQUAL(int(TEARDOWN_HOOK), int(teardown.step));
    now += TEARDOWN_REPORT_MICROSECONDS;
    launcher_teardown_step(&teardown, &held, now, &slow);
    CHECK_EQUAL(0, slow);
    now += 1;
    CHECK_EQUAL(int(TEARDOWN_HOOK), int(launcher_teardown_step(&teardown, &held, now, &slow)));
    CHECK_EQUAL(1, slow);
    // Ten minutes on, still waiting, and not reported again.
    now += 600000000;
    CHECK_EQUAL(int(TEARDOWN_HOOK), int(launcher_teardown_step(&teardown, &held, now, &slow)));
    CHECK_EQUAL(0, slow);
    // The next step's wait is timed from its own start.
    const teardown_seen done = AllDone();
    CHECK_EQUAL(int(TEARDOWN_TIMERS), int(launcher_teardown_step(&teardown, &done, now, &slow)));
    teardown_seen timers = AllDone();
    timers.timers_gone = 0;
    now += TEARDOWN_REPORT_MICROSECONDS;
    launcher_teardown_step(&teardown, &timers, now, &slow);
    CHECK_EQUAL(0, slow);
    launcher_teardown_step(&teardown, &timers, now + 1, &slow);
    CHECK_EQUAL(1, slow);
}

TEST(HandlersAreCountedUntilTheyRanAndNoneIsHandedOnceTheTeardownStarted)
{
    launcher_state state;
    launcher_state_init(&state);
    CHECK(launcher_state_valid(&state));
    CHECK_EQUAL(1, launcher_state_hand_handler(&state));
    CHECK_EQUAL(1, launcher_state_hand_handler(&state));
    CHECK_EQUAL(2u, launcher_state_pending(&state));
    launcher_state_handler_ran(&state);
    CHECK_EQUAL(1u, launcher_state_pending(&state));
    launcher_state_begin_teardown(&state);
    CHECK_EQUAL(0, launcher_state_hand_handler(&state));
    CHECK_EQUAL(1u, launcher_state_pending(&state));
    // The teardown's own unload is counted all the same: the teardown waits for it.
    launcher_state_count_handler(&state);
    CHECK_EQUAL(2u, launcher_state_pending(&state));
    launcher_state_handler_ran(&state);
    launcher_state_handler_ran(&state);
    CHECK_EQUAL(0u, launcher_state_pending(&state));
    // A handler that did not find the state changes nothing.
    launcher_state_handler_ran(nullptr);
    CHECK_EQUAL(0u, launcher_state_pending(&state));
}

TEST(OnlyABlockWithTheMarkIsALauncherState)
{
    launcher_state state;
    launcher_state_init(&state);
    CHECK(launcher_state_valid(&state));
    CHECK(!launcher_state_valid(nullptr));
    state.mark ^= 1u;
    CHECK(!launcher_state_valid(&state));
}

TEST(TheTeardownIsSeenOnlyOnceItBegan)
{
    launcher_state state;
    launcher_state_init(&state);
    const int before = launcher_state_tearing_down(&state);

    launcher_state_begin_teardown(&state);

    CHECK(!before && launcher_state_tearing_down(&state));
}

TEST(TheViewsUnloadIsSeenFromItsAskUntilItsHandlerClearsIt)
{
    launcher_state state;
    launcher_state_init(&state);
    const int before = launcher_state_view_unloading(&state);

    launcher_state_set_view_unloading(&state, 1);
    const int asked = launcher_state_view_unloading(&state);
    launcher_state_set_view_unloading(&state, 0);

    CHECK(!before && asked && !launcher_state_view_unloading(&state));
}

TEST(TheUninstallIsSeenOnlyAfterTheAppsFolderWasThereAndThenMissedThreeLooksInARow)
{
    uninstall_watch watch = {0, 0, 0};
    // Not there from the start: the app's folder was never seen, nothing to see.
    for (int look = 0; look < 5; ++look)
    {
        CHECK_EQUAL(0, uninstall_watch_step(&watch, 0, 0));
    }
    CHECK_EQUAL(0, uninstall_watch_step(&watch, 1, 0));
    // A look that fails now and then is no uninstall.
    CHECK_EQUAL(0, uninstall_watch_step(&watch, 0, 0));
    CHECK_EQUAL(0, uninstall_watch_step(&watch, 0, 0));
    CHECK_EQUAL(0, uninstall_watch_step(&watch, 1, 0));
    CHECK_EQUAL(0, uninstall_watch_step(&watch, 0, 0));
    CHECK_EQUAL(0, uninstall_watch_step(&watch, 0, 0));
    CHECK_EQUAL(1, uninstall_watch_step(&watch, 0, 0));
    // Once seen, it stays so, even should a new install come back.
    CHECK_EQUAL(1, uninstall_watch_step(&watch, 1, 0));
    for (int look = 0; look < 300; ++look)
    {
        CHECK_EQUAL(1, uninstall_watch_step(&watch, 0, 0));
    }
}

TEST(TheUninstallsRequestIsSeenAtOnceAndStaysSeen)
{
    uninstall_watch watch = {0, 0, 0};
    CHECK_EQUAL(0, uninstall_watch_step(&watch, 1, 0));

    const int uninstalled = uninstall_watch_step(&watch, 1, 1);

    CHECK_EQUAL(1, uninstalled);
    CHECK_EQUAL(1, uninstall_watch_step(&watch, 1, 0));
}

TEST(ACancelHintCallUnderWayHoldsTheTeardownsLastStep)
{
    launcher_state state;
    launcher_state_init(&state);
    launcher_state_begin_teardown(&state);
    // A call paf runs after the timers' step: it counts itself, and the handlers' step waits.
    launcher_state_hint_call_begins(&state);
    CHECK_EQUAL(0u, launcher_state_pending(&state));
    CHECK_EQUAL(1u, launcher_state_busy(&state));
    std::uint64_t now = 0;
    launcher_teardown teardown = {TEARDOWN_HANDLERS, now, 0};
    teardown_seen seen = AllDone();
    seen.pending_handlers = launcher_state_busy(&state);
    CHECK_EQUAL(int(TEARDOWN_HANDLERS), int(Step(teardown, seen, now)));
    launcher_state_hint_call_ends(&state);
    seen.pending_handlers = launcher_state_busy(&state);
    CHECK_EQUAL(int(TEARDOWN_DONE), int(Step(teardown, seen, now)));
}

TEST(ThePanelsTimerIsArmedAgainOnItsPageUntilItsLastCallRan)
{
    // Its page went: no timer of it is left.
    CHECK_EQUAL(int(PANEL_STOP_DONE), int(panel_stop_rule(0, 0, 0)));
    CHECK_EQUAL(int(PANEL_STOP_DONE), int(panel_stop_rule(0, 0, 1)));
    // Armed, the last call is still to come.
    CHECK_EQUAL(int(PANEL_STOP_WAIT), int(panel_stop_rule(1, 1, 0)));
    // A page made anew where the old one was, or the last call midway: armed again.
    CHECK_EQUAL(int(PANEL_STOP_ARM_AGAIN), int(panel_stop_rule(1, 0, 0)));
    // The last call ran: done once no timer is left on the page.
    CHECK_EQUAL(int(PANEL_STOP_WAIT), int(panel_stop_rule(1, 1, 1)));
    CHECK_EQUAL(int(PANEL_STOP_DONE), int(panel_stop_rule(1, 0, 1)));
}

TEST(TheStartKeepsItsThreadOnlyWithTheFlagAndAnIdTheFlagHolds)
{
    // No flag: no thread is made, and a stop finds nothing.
    CHECK_EQUAL(int(LAUNCHER_START_NOTHING), int(launcher_start_rule(0, 0, 0)));
    // No thread: the flag goes again.
    CHECK_EQUAL(int(LAUNCHER_START_DROP_FLAG), int(launcher_start_rule(1, 0, 0)));
    // An id wider than the flag's 32 bits: the thread is stopped and joined at once.
    CHECK_EQUAL(int(LAUNCHER_START_STOP_THREAD),
                int(launcher_start_rule(1, 1, 0x100000000ull | 0x01000000ull)));
    CHECK_EQUAL(int(LAUNCHER_START_RUNNING), int(launcher_start_rule(1, 1, 0x01000000ull)));
    CHECK_EQUAL(int(LAUNCHER_START_RUNNING), int(launcher_start_rule(1, 1, 0xffffffffull)));
}

TEST(TheThreadWaitsForTheXmbAndTheDiskAndLeavesAtTheStop)
{
    const std::uint64_t thread = 0x01000003ull;
    CHECK_EQUAL(int(LAUNCHER_WAIT_ON), int(launcher_wait_rule(thread, 0, 0)));
    CHECK_EQUAL(int(LAUNCHER_WAIT_ON), int(launcher_wait_rule(thread, 1, 0)));
    CHECK_EQUAL(int(LAUNCHER_WAIT_ON), int(launcher_wait_rule(thread, 0, 1)));
    CHECK_EQUAL(int(LAUNCHER_WAIT_READY), int(launcher_wait_rule(thread, 1, 1)));
    // The stop wins over both being there.
    CHECK_EQUAL(int(LAUNCHER_WAIT_STOPPED),
                int(launcher_wait_rule(thread | LAUNCHER_FLAG_STOP, 1, 1)));
    CHECK_EQUAL(int(LAUNCHER_WAIT_STOPPED),
                int(launcher_wait_rule(thread | LAUNCHER_FLAG_STOP, 0, 0)));
}

TEST(TheStopJoinsOnlyAnEndedThreadAndFindsNothingWithoutTheFlag)
{
    const std::uint64_t thread = 0x01000003ull;
    CHECK_EQUAL(int(LAUNCHER_STOP_NOTHING), int(launcher_stop_rule(LAUNCHER_FIND_MISSING, 0)));
    // A flag found is looked at alone: what a missing one would read counts for nothing.
    CHECK_EQUAL(int(LAUNCHER_STOP_NOTHING),
                int(launcher_stop_rule(LAUNCHER_FIND_MISSING, LAUNCHER_FLAG_ENDED)));
    // lv2 gave no answer: the stop looks again, and never takes it for a missing flag.
    CHECK_EQUAL(int(LAUNCHER_STOP_WAIT), int(launcher_stop_rule(LAUNCHER_FIND_FAILED, 0)));
    CHECK_EQUAL(int(LAUNCHER_STOP_WAIT),
                int(launcher_stop_rule(LAUNCHER_FIND_FAILED, LAUNCHER_FLAG_ENDED)));
    CHECK_EQUAL(int(LAUNCHER_STOP_WAIT),
                int(launcher_stop_rule(LAUNCHER_FIND_FOUND, thread | LAUNCHER_FLAG_STOP)));
    CHECK_EQUAL(int(LAUNCHER_STOP_JOIN),
                int(launcher_stop_rule(LAUNCHER_FIND_FOUND,
                                       thread | LAUNCHER_FLAG_STOP | LAUNCHER_FLAG_ENDED)));
    // The marks leave the thread's id as it was.
    CHECK_EQUAL(thread,
                (thread | LAUNCHER_FLAG_STOP | LAUNCHER_FLAG_ENDED) & LAUNCHER_FLAG_THREAD_BITS);
}

TEST(AStopDuringTheWaitEndsTheThreadBeforeItsWorkAndTheFlagGoesWithTheStopsHold)
{
    // The start made the flag and put the thread's id in; the thread waits for the XMB.
    const std::uint64_t thread = 0x01000003ull;
    std::uint64_t pattern = 0;
    CHECK_EQUAL(int(LAUNCHER_START_RUNNING), int(launcher_start_rule(1, 1, thread)));
    pattern |= thread & LAUNCHER_FLAG_THREAD_BITS;
    CHECK_EQUAL(int(LAUNCHER_WAIT_ON), int(launcher_wait_rule(pattern, 0, 0)));
    // The stop found the flag and asks; it waits until the thread ended.
    pattern |= LAUNCHER_FLAG_STOP;
    CHECK_EQUAL(int(LAUNCHER_STOP_WAIT), int(launcher_stop_rule(LAUNCHER_FIND_FOUND, pattern)));
    // The thread leaves its wait before any of its work, even with the XMB up by now.
    CHECK_EQUAL(int(LAUNCHER_WAIT_STOPPED), int(launcher_wait_rule(pattern, 1, 1)));
    // It gives its own hold up, as the stop holds the flag too, and marks its end.
    CHECK(launcher_stop_asked(pattern));
    pattern |= LAUNCHER_FLAG_ENDED;
    CHECK_EQUAL(int(LAUNCHER_STOP_JOIN), int(launcher_stop_rule(LAUNCHER_FIND_FOUND, pattern)));
    CHECK_EQUAL(thread, pattern & LAUNCHER_FLAG_THREAD_BITS);
}

TEST(TheThreadEndsOnlyOnceTheStopAsked)
{
    CHECK(!launcher_stop_asked(0x01000003ull));
    CHECK(launcher_stop_asked(0x01000003ull | LAUNCHER_FLAG_STOP));
}

TEST(TheFlagsKeyIsTheVshProcesssOwnSoARestartedVshNeverMeetsTheOldOnesFlag)
{
    // "CSUL" over the process id: the start and the stop of one VSH come to the same key.
    CHECK_EQUAL(0x4353554c01000500ull, launcher_flag_key(0x01000500u));
    CHECK_EQUAL(launcher_flag_key(0x01000500u), launcher_flag_key(0x01000500u));
    // The VSH a game's exit starts anew has another id, and so another key.
    CHECK(launcher_flag_key(0x01000500u) != launcher_flag_key(0x01000600u));
    CHECK_EQUAL(0x4353554cffffffffull, launcher_flag_key(0xffffffffu));
}

TEST(OneLookAtTheTmpFolderAnswersEachRequestByItsWholeName)
{
    const std::vector<std::pair<const char *, enum round_file>> requests{
        {CSU_MENU_RELEASE, ROUND_FILE_MENU_RELEASE},
        {CSU_LAUNCH_REQUEST, ROUND_FILE_LAUNCH},
        {CSU_MENU_REFOCUS, ROUND_FILE_MENU_REFOCUS},
        {CSU_CANCEL_HINT_REQUEST, ROUND_FILE_CANCEL_HINT},
        {CSU_NOTIFY_REQUEST, ROUND_FILE_NOTIFY},
        {CSU_REGISTER_REQUEST, ROUND_FILE_REGISTER},
        {CSU_REGISTER_TAKING, ROUND_FILE_REGISTER_TAKING},
        {CSU_UNINSTALL_REQUEST, ROUND_FILE_UNINSTALL}};
    for (const auto &request : requests)
    {
        const std::string path = request.first;
        CHECK_EQUAL(std::string(CSU_TMP_DIR), path.substr(0, sizeof CSU_TMP_DIR - 1));
        round_files files;
        round_files_clear(&files);
        round_files_note(&files, path.c_str() + sizeof CSU_TMP_DIR - 1);
        for (int file = 0; file < ROUND_FILE_COUNT; ++file)
        {
            CHECK_EQUAL(file == request.second,
                        bool(round_files_has(&files, static_cast<enum round_file>(file))));
        }
        CHECK_EQUAL(0, int(files.batch.seen.count + files.batch.ended.count));
    }
}

TEST(TheLookTakesNoOtherNameForARequestAndListsTheEndedFlows)
{
    round_files files;
    round_files_clear(&files);
    // The app's and the menu's other files, a name a request's starts, one that starts it.
    for (const char *name : {"launcher_state", "pad_state", "menu_target", "launc", "launch.tmp",
                             "notify_", "register.taking.old", ".", ".."})
    {
        round_files_note(&files, name);
    }
    CHECK_EQUAL(0u, files.present);
    round_files_note(&files, "batch_seen_2abc0010");
    round_files_note(&files, "batch_ended_2abc0020");
    round_files_note(&files, "notify");
    CHECK_EQUAL(1, int(files.batch.seen.count));
    CHECK_EQUAL(1, int(files.batch.ended.count));
    CHECK(round_files_has(&files, ROUND_FILE_NOTIFY));
    CHECK(!round_files_has(&files, ROUND_FILE_LAUNCH));
    // A look that cannot read the folder finds nothing.
    round_files_clear(&files);
    CHECK_EQUAL(0u, files.present);
    CHECK_EQUAL(0, int(files.batch.seen.count + files.batch.ended.count));
}
