// SPDX-License-Identifier: GPL-3.0-or-later
// The XMB's rows start Cloud Save Utility through this VSH plugin, the way its own icon starts it;
// without webMAN MOD to run their scripts, it puts the app's proxy in their way (proxy_map_rule.h),
// with webMAN's proxy beside it for webMAN's own rows (proxy_forward_rule.h).
// The app's results show through it too, as the XMB's notifications, and the saves it downloaded
// are registered through it in the system's saved data list; its copy and delete bars get the
// system's "Cancel" from it. And Triangle on one of the app's rows with options opens the save
// menu, whose view (plugin/menu) the plugin loads and unloads; a save row the focus rests on gets
// the system's info panel (row_panel.h). In the app's Local Storage folder, the system's Saved Data
// Utility, it gives a save's Options menu the app's Copy and Copy Multiple (sdu_hook.h).
//
// The module's only segment is read-only once loaded, as the PS3 refuses to load a segment that
// is both writable and executable; so nothing here writes to a global. Cobra starts the module
// while the VSH mounts /dev_hdd0, before the VSH's heap and files can be counted on: the start
// makes only the launcher's event flag, which the stop finds by its key (launcher_flag.h), and the
// thread, which waits for the XMB and the disk before it does anything else. Cobra unloads the
// module as soon as its stop returns, whatever it answers: so the stop has the thread tear all
// down through the flag, and returns only once it joined the thread. The app's uninstall has the
// same teardown run; the thread then waits until the stop, or the restart, ends it. While another
// game than the app is in front, the thread keeps quiet (game_front_rule.h).

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/prx.h>
#include <sys/prx_module.h>
#include <sys/systime.h>
#include <sys/thread.h>

#include "app_start.h"
#include "batch_flow.h"
#include "cancel_hint.h"
#include "heap_address.h"
#include "item_menu.h"
#include "launcher_flag.h"
#include "launcher_flag_rule.h"
#include "launcher_state.h"
#include "launcher_teardown.h"
#include "loaded_stamp.h"
#include "uninstall_watch.h"
#include "menu_recovery.h"
#include "menu_view.h"
#include "notices.h"
#include "csu_log.h"
#include "csu_file.h"
#include "csu_text.h"
#include "folder_owner.h"
#include "game_front.h"
#include "plugin_paths.h"
#include "pad.h"
#include "proxy_forward.h"
#include "proxy_map.h"
#include "webman_proxy.h"
#include "paf.h"
#include "row_panel.h"
#include "save_register.h"
#include "sdu_hook.h"
#include "user_lists.h"
#include "vsh_types.h"
#include "vsh_plugins.h"
#include "xsetting.h"

// Room for the folder row's own list file, which the app keeps far shorter.
#define FOLDER_FILE_BYTES 1024

// Triangle is polled about 30 times a second, so a short press is not missed; the request files
// are looked at every ninth poll, about every 0.3 s.
static const unsigned int kPadPollMicroseconds = 33333;
// While explore_plugin is not loaded, as between a user's logout and the next login, the user is
// looked at this often: explore_plugin reads the folder row's file about 1.5 s after it loads
// again, by then for the user who logged in (measured on RPCS3).
static const unsigned int kUserPollMicroseconds = 10000;
static const int kPadPollsPerRound = 9;
// While another game is in front, the thread looks as often as it polls otherwise.
static const unsigned int kQuietRoundMicroseconds = 300000;
// The teardown looks again every 20 ms; the stop at the flag every 10 ms.
static const unsigned int kTeardownPollMicroseconds = 20000;
static const unsigned int kStopPollMicroseconds = 10000;
// A handler of paf's that counted itself as run still returns from the module's code: 50 ms.
static const unsigned int kHandlerGraceMicroseconds = 50000;
// Until the XMB and the disk are there, the thread looks once a second.
static const uint64_t kVshWaitMicroseconds = 1000000;
// The flag's wait without an end.
static const uint64_t kNoTimeout = 0;
// The disk the thread looks at before it writes anything.
static const char kDiskProbe[] = "/dev_hdd0/tmp";
// The watching thread waits most of the time; its stack holds an item's texts and a list's URL,
// which the save menu reads.
static const s32 kThreadPriority = 3000;
static const u64 kThreadStackBytes = 0x8000;

/**
 * One round of the teardown: its step's work, then what it waits for. The hook and the panel are
 * asked to stop from the first round on; the steps end in their order.
 */
static enum teardown_step teardown_round(launcher_teardown *teardown, launcher_state *state,
                                         sdu_hook *hook, row_panel *panel,
                                         enum proxy_forward_state *forward)
{
    switch (teardown->step)
    {
    case TEARDOWN_MENU_CLOSE:
        // No load or unload of the view is under way by now: the step before waited for both.
        if (menu_view_loaded() && !menu_view_unloading(state))
        {
            menu_recover();
        }
        break;
    case TEARDOWN_MENU_UNLOAD:
        if (!menu_view_take_release(state))
        {
            menu_view_unload(state);
        }
        // webMAN's proxy is no code of the module's: the teardown waits only for paf's handler.
        proxy_forward_release(state, forward);
        break;
    default:
        break;
    }
    batch_flow_free_ended();
    // The handlers' count takes the cancel hint's calls in too (cancel_hint.c).
    const teardown_seen seen = {(uint8_t)menu_view_loaded(), launcher_state_busy(state),
                                (uint8_t)sdu_hook_round(hook, 1),
                                (uint8_t)(row_panel_stop(panel) && cancel_hint_idle(state))};
    int slow = 0;
    const enum teardown_step step =
        launcher_teardown_step(teardown, &seen, (uint64_t)sysGetSystemTime(), &slow);
    if (slow)
    {
        csu_log_value("teardown waits long at step", (uint32_t)step);
    }
    return step;
}

/**
 * Deletes the requests and states a launcher of an earlier start of the console left, which this
 * one would otherwise take as its own.
 */
static void forget_stale_files(void)
{
    // A request left from before the console started, as when the user used a row before the
    // restart that loads this plugin, would start the app unasked.
    cellFsUnlink(CSU_LAUNCH_REQUEST);
    // Results left so would be shown as new, and a bar's ask would go to another dialog.
    cellFsUnlink(CSU_NOTIFY_REQUEST);
    cellFsUnlink(CSU_CANCEL_HINT_REQUEST);
    // No save menu is open yet.
    cellFsUnlink(CSU_MENU_TARGET);
    cellFsUnlink(CSU_MENU_RELEASE);
    cellFsUnlink(CSU_MENU_REFOCUS);
    cellFsUnlink(CSU_XMB_STATE);
    cellFsUnlink(CSU_MENU_LOOK);
    cellFsUnlink(CSU_DIALOG_OPEN);
    // A query's address from before the console started; no worker of it runs now.
    cellFsUnlink(CSU_QUERY_OPEN);
    // A request left by an uninstall whose launcher never took it would tear this launcher down
    // unasked.
    cellFsUnlink(CSU_UNINSTALL_REQUEST);
    batch_flow_forget();
}

/**
 * What the watch keeps between its rounds: the thread's own, as nothing here writes to a global.
 */
typedef struct
{
    launcher_state *state;
    /** The Saved Data Utility's hook; NULL when it could not be made. */
    sdu_hook *hook;
    /**
     * The info panel's state, which its timer in paf's job keeps once armed: the thread outlives
     * every page the timer may be on, until the teardown stopped the timer.
     */
    row_panel panel;
    save_register registry;
    /** The VSH's pad state and Triangle's last state. */
    vsh_pad pad;
    int triangle_was_down;
    /** The results taken but not shown yet. */
    char notices[NOTICES_BYTES];
    uint64_t taken;
    /** idle_plugin's place: the app's proxy in it or not (proxy_map_rule.h). */
    proxy_place proxy;
    /** Where webMAN's proxy is as the launcher's view (proxy_forward_rule.h). */
    enum proxy_forward_state forward;
    /** What the folder row's file was last pointed for (follow_user). */
    folder_owner_seen folder;
} watch_context;

/**
 * Reads the folder row's own list file whole. A run that ended between taking the file away and
 * putting its next one in place (replace_folder_file) left only the next one, which is whole: it
 * takes the file's place first.
 * @param text receives the file, NUL-ended; FOLDER_FILE_BYTES
 * @return 0 when it cannot be read, or may not have fit
 */
static int read_folder_file(char *text)
{
    if (!csu_file_exists(CSU_FOLDER_LIST_PATH) && csu_file_exists(CSU_FOLDER_LIST_NEXT_PATH))
    {
        cellFsRename(CSU_FOLDER_LIST_NEXT_PATH, CSU_FOLDER_LIST_PATH);
    }
    const int64_t read = csu_read_file(CSU_FOLDER_LIST_PATH, text, FOLDER_FILE_BYTES);
    return read > 0 && read < FOLDER_FILE_BYTES - 1;
}

/**
 * Replaces the folder row's own list file without its ever being found cut short: the text is
 * written whole beside it first, then takes its place.
 * @return 1 when the file is the text
 */
static int replace_folder_file(const char *text)
{
    if (!csu_write_file(CSU_FOLDER_LIST_NEXT_PATH, text))
    {
        csu_remove_file(CSU_FOLDER_LIST_NEXT_PATH);
        return 0;
    }
    // lv2 may refuse to rename over a file; then the file goes first.
    return cellFsRename(CSU_FOLDER_LIST_NEXT_PATH, CSU_FOLDER_LIST_PATH) == 0 ||
           (cellFsUnlink(CSU_FOLDER_LIST_PATH) == 0 &&
            cellFsRename(CSU_FOLDER_LIST_NEXT_PATH, CSU_FOLDER_LIST_PATH) == 0);
}

/**
 * Points the folder row's own list file at the logged-in user's lists, or at the signed-out ones
 * when the user has none (folder_owner.h), once the user or the user's menu is another than at the
 * last look; a look costs one stat of the menu's file. The file is written only when that changes
 * it, and only once the disk can be written. What is not done, as before the app's first run, is
 * looked at again at the next look.
 * @param seen what the file was last pointed for, which it updates once the file is pointed
 */
static void follow_user(folder_owner_seen *seen)
{
    const int32_t user = xsetting_users()->GetCurrentUserNumber();
    char folder[USER_LISTS_DIR_BYTES] = "";
    char menu[USER_LISTS_DIR_BYTES - 1 + sizeof CSU_MENU_LIST_FILE];
    int has_menu = 0;
    if (user_lists_directory_of(user, folder))
    {
        const size_t length = csu_text_append(menu, 0, sizeof menu, folder);
        csu_text_append(menu, length, sizeof menu, CSU_MENU_LIST_FILE);
        has_menu = csu_file_exists(menu);
    }
    if (!folder_owner_changed(seen, user, has_menu))
    {
        return;
    }
    char text[FOLDER_FILE_BYTES];
    CellFsStat disk;
    if (!read_folder_file(text) ||
        (folder_owner_point(text, folder, has_menu) &&
         (cellFsStat(kDiskProbe, &disk) != 0 || !replace_folder_file(text))))
    {
        return;
    }
    seen->user = user;
    seen->has_menu = has_menu;
}

/**
 * Waits a while, and while explore_plugin is not loaded follows the user meanwhile
 * (kUserPollMicroseconds).
 */
static void wait_following_user(watch_context *watch, unsigned int microseconds)
{
    if (View_Find(VSH_EXPLORE_PLUGIN) != 0)
    {
        sysUsleep(microseconds);
        return;
    }
    for (unsigned int waited = 0; waited < microseconds; waited += kUserPollMicroseconds)
    {
        follow_user(&watch->folder);
        const unsigned int left = microseconds - waited;
        sysUsleep(left < kUserPollMicroseconds ? left : kUserPollMicroseconds);
    }
}

/**
 * One round of serving the XMB: the folder row's file for the logged-in user, the proxy the rows
 * run through, the rows' requests, the app's results and downloaded saves, the save menu's release
 * and recovery, the timers' rounds and Triangle, which it polls for the rest of the round.
 */
static void serve_round(watch_context *watch)
{
    launcher_state *state = watch->state;
    follow_user(&watch->folder);
    const int webman_proxy_there = csu_file_exists(WEBMAN_PROXY_SPRX);
    proxy_map_update(&watch->proxy, webman_proxy_there);
    proxy_forward_update(state, watch->proxy.mapped && webman_proxy_there, &watch->forward);
    sdu_hook_round(watch->hook, 0);
    // The view's unload is asked for before the app a menu row asked for starts.
    const int released = menu_view_take_release(state);
    if (released)
    {
        sdu_hook_refocus(watch->hook);
    }
    CellFsStat status;
    // The request waits a round after the save menu's view was released, and while it is
    // still loaded: game_ext_plugin is only asked for once paf is done with the view.
    if (!released && cellFsStat(CSU_LAUNCH_REQUEST, &status) == 0 && !menu_view_loaded())
    {
        cellFsUnlink(CSU_LAUNCH_REQUEST);
        app_start(state);
    }
    if (cellFsStat(CSU_MENU_REFOCUS, &status) == 0)
    {
        cellFsUnlink(CSU_MENU_REFOCUS);
        // A view paf unloads already has nothing left to recover.
        if (!menu_view_unloading(state))
        {
            menu_recover();
        }
    }
    batch_flow_free_ended();
    cancel_hint_round(state);
    row_panel_round(&watch->panel);
    if (cellFsStat(CSU_NOTIFY_REQUEST, &status) == 0)
    {
        notices_take(watch->notices, &watch->taken);
    }
    // They show once the user is back on the XMB, with explore_plugin loaded, whose texts they
    // use; while the app runs they would show without them.
    if (watch->taken > 0 && View_Find(VSH_EXPLORE_PLUGIN) != 0)
    {
        notices_show(watch->notices, watch->taken);
        watch->taken = 0;
    }
    // The app's downloads are registered on the XMB too, as explore_plugin runs the commands;
    // not while a game runs, as the in-game XMB loads explore_plugin while the app may still
    // write the request, nor while the save menu is open, whose commands they would hold up.
    if (save_register_waiting(&watch->registry) && View_Find(VSH_EXPLORE_PLUGIN) != 0 &&
        View_Find(VSH_GAME_PLUGIN) == 0 && !menu_view_loaded())
    {
        save_register_round(&watch->registry);
    }
    for (int poll = 0; poll < kPadPollsPerRound; ++poll)
    {
        if (pad_triangle_pressed(&watch->pad, &watch->triangle_was_down))
        {
            item_menu_open_for_focused_item(state);
        }
        wait_following_user(watch, kPadPollMicroseconds);
    }
}

/**
 * Waits for the rows' requests, the app's results, downloaded saves and bars, the save menu's
 * release, the recovery request and Triangle; keeps the selection page's rows up, and frees its
 * batch once it ended; keeps the save rows' info panel's timer and the Saved Data Utility hook's
 * timer armed. Once the module's stop asks, or the app is uninstalled, it tears all down
 * (launcher_teardown.h) and deletes the states it keeps.
 * @param flag the launcher's event flag, whose stop it looks at
 * @param state the launcher's state, which it frees as it ends
 * @param seen what the folder row's file was last pointed for (follow_user)
 */
static void watch(launcher_flag flag, launcher_state *state, folder_owner_seen seen)
{
    forget_stale_files();
    // Without the note the app offers a restart each time it starts.
    if (!loaded_stamp_note())
    {
        csu_log("launcher's file not noted");
    }
    watch_context context;
    context.state = state;
    context.taken = 0;
    context.proxy = (proxy_place){0};
    context.forward = PROXY_FORWARD_NONE;
    context.folder = seen;
    // The app's register request, and one taken whose batch a shutdown cut short, are kept: their
    // saves are still to be registered.
    save_register_init(&context.registry);
    // Without the pad state, the save menu does not open; the rest works as before.
    context.pad = pad_find();
    if (!pad_found(&context.pad))
    {
        csu_log("pad state not found: Triangle is off");
    }
    if (!pad_keep(&context.pad))
    {
        csu_log("pad state not kept");
    }
    context.triangle_was_down = 0;
    row_panel_init(&context.panel);
    // A timer keeps it in paf's job, like the panel; it is on the heap, as hooked objects use it.
    context.hook = sdu_hook_make(state);
    if (context.hook == NULL)
    {
        csu_log("saved data utility hook not made");
    }
    uninstall_watch app_watch = {0, 0, 0};
    int tearing_down = 0;
    launcher_teardown teardown;
    game_front_watch front;
    game_front_init(&front);
    int quiet = 0;
    for (;;)
    {
        const int stop = launcher_stop_asked(launcher_flag_pattern(flag));
        // While another game is in front nothing here serves it (game_front_rule.h): no file is
        // polled, nothing armed and Triangle left alone. The timers stop themselves in paf's job.
        const int now_quiet = !tearing_down && !stop && game_front_read(&front) == GAME_FRONT_OTHER;
        if (now_quiet != quiet)
        {
            quiet = now_quiet;
            sdu_hook_game_in_front(context.hook, quiet);
            row_panel_game_in_front(&context.panel, quiet);
            // A Triangle held as the game ends is no press.
            context.triangle_was_down = 1;
        }
        if (quiet)
        {
            sysUsleep(kQuietRoundMicroseconds);
            continue;
        }
        const int uninstalled = uninstall_watch_step(&app_watch, csu_file_exists(CSU_APP_ROOT),
                                                     csu_file_exists(CSU_UNINSTALL_REQUEST));
        if (!tearing_down && (stop || uninstalled))
        {
            csu_log(stop ? "stop: tearing down" : "uninstalled: tearing down");
            launcher_state_begin_teardown(state);
            proxy_map_release(&context.proxy);
            launcher_teardown_start(&teardown, (uint64_t)sysGetSystemTime());
            tearing_down = 1;
        }
        if (!tearing_down)
        {
            serve_round(&context);
            continue;
        }
        if (teardown_round(&teardown, state, context.hook, &context.panel, &context.forward) ==
            TEARDOWN_DONE)
        {
            break;
        }
        sysUsleep(kTeardownPollMicroseconds);
    }
    sysUsleep(kHandlerGraceMicroseconds);
    csu_log("torn down: the launcher's states go");
    // Two rounds free every flow that ended: a launcher loaded again would only forget them.
    batch_flow_free_ended();
    batch_flow_free_ended();
    cellFsUnlink(CSU_PAD_STATE);
    // The uninstall's request is done with, and no launcher runs any more.
    cellFsUnlink(CSU_UNINSTALL_REQUEST);
    cellFsUnlink(CSU_LAUNCHER_LOADED);
    // Nothing reads the state any more: the handlers ran, and none is handed after the teardown.
    cellFsUnlink(CSU_LAUNCHER_STATE);
    launcher_state_forget(state);
    vsh_delete(state);
}

/**
 * Waits until the XMB is up and the disk can be written, as Cobra starts the module before both.
 * Until the XMB is up, as before the user logs in at the console's start, it follows the user
 * (follow_user) every kUserPollMicroseconds.
 * @param seen what the folder row's file was last pointed for, which it updates
 * @return 0 when the stop asked meanwhile
 */
static int wait_for_vsh(launcher_flag flag, folder_owner_seen *seen)
{
    for (;;)
    {
        CellFsStat status;
        const int xmb_up = View_Find(VSH_EXPLORE_PLUGIN) != 0;
        const int disk_ready = xmb_up && cellFsStat(kDiskProbe, &status) == 0;
        switch (launcher_wait_rule(launcher_flag_pattern(flag), xmb_up, disk_ready))
        {
        case LAUNCHER_WAIT_STOPPED:
            return 0;
        case LAUNCHER_WAIT_READY:
            return 1;
        default:
            if (!xmb_up)
            {
                follow_user(seen);
            }
            launcher_flag_wait_for_stop(flag,
                                        xmb_up ? kVshWaitMicroseconds : kUserPollMicroseconds);
            break;
        }
    }
}

/**
 * The launcher's state on the heap, its address in CSU_LAUNCHER_STATE for paf's handlers.
 * @return NULL when it cannot be made or kept: the launcher does nothing then
 */
static launcher_state *make_state(void)
{
    // A state left from before the console started names a block of that start's heap.
    cellFsUnlink(CSU_LAUNCHER_STATE);
    launcher_state *state = (launcher_state *)vsh_new(sizeof(launcher_state));
    if (state == NULL)
    {
        csu_log("no room for the launcher's state: the launcher does nothing");
        return NULL;
    }
    launcher_state_init(state);
    if (!heap_address_write(CSU_LAUNCHER_STATE, state))
    {
        launcher_state_forget(state);
        vsh_delete(state);
        csu_log("launcher state not kept: the launcher does nothing");
        return NULL;
    }
    return state;
}

/**
 * The launcher's thread. It ends only once the stop asked, which holds the flag itself until it
 * joined the thread: so the thread gives its own hold up, and the flag goes with the stop's.
 * @param argument the launcher's event flag, the start's handle, which the thread takes over
 */
static void run(void *argument)
{
    const launcher_flag flag = (launcher_flag)(uintptr_t)argument;
    // The user's lists are followed from the start: the console starts the launcher before the user
    // logs in.
    folder_owner_seen seen = FOLDER_OWNER_NOT_SEEN;
    if (wait_for_vsh(flag, &seen))
    {
        // lv2's thread ids are taken to fit in 32 bits (launcher_flag_rule.h): seen here.
        csu_log_value("launcher runs, thread",
                      (uint32_t)(launcher_flag_pattern(flag) & LAUNCHER_FLAG_THREAD_BITS));
        launcher_state *state = make_state();
        if (state != NULL)
        {
            watch(flag, state, seen);
        }
    }
    // Torn down after the app's uninstall, or doing nothing: it waits until the stop, or the
    // restart, ends it.
    while (!launcher_stop_asked(launcher_flag_pattern(flag)))
    {
        launcher_flag_wait_for_stop(flag, kNoTimeout);
    }
    launcher_flag_set(flag, LAUNCHER_FLAG_ENDED);
    launcher_flag_drop(flag);
    sysThreadExit(0);
}

/**
 * Cobra calls it on a thread of its own as the VSH mounts /dev_hdd0: it makes the flag and the
 * thread, by system calls alone, and nothing that needs the VSH's heap or its files.
 */
int module_start(size_t args, void *argp)
{
    (void)args;
    (void)argp;
    launcher_flag flag = 0;
    const int flag_made = launcher_flag_make(&flag);
    sys_ppu_thread_t thread = 0;
    const int thread_made =
        flag_made &&
        sysThreadCreate(&thread, run, (void *)(uintptr_t)flag, kThreadPriority, kThreadStackBytes,
                        THREAD_JOINABLE, (char *)"csu_launcher") == 0;
    switch (launcher_start_rule(flag_made, thread_made, thread))
    {
    case LAUNCHER_START_DROP_FLAG:
        launcher_flag_drop(flag);
        break;
    case LAUNCHER_START_STOP_THREAD:
    {
        // The thread sees the stop before anything else, and gives the flag up itself. A flag that
        // takes no bits would leave it running, joined for good: it runs on then, and its stop,
        // which finds no id, covers its end otherwise.
        if (launcher_flag_set(flag, LAUNCHER_FLAG_STOP))
        {
            uint64_t exit_code = 0;
            sysThreadJoin(thread, &exit_code);
        }
        break;
    }
    case LAUNCHER_START_RUNNING:
        // Should it not be set, the stop cannot join the thread and covers its end otherwise:
        // asking the thread to stop and joining it here would hold the VSH's mount up for good
        // when the flag takes no bits at all.
        launcher_flag_set(flag, thread & LAUNCHER_FLAG_THREAD_BITS);
        break;
    default:
        break;
    }
    return SYS_PRX_RESIDENT;
}

/**
 * Cobra calls it on a thread of its own, with a small stack, only once the start returned, and
 * unloads the module as soon as it returns, whatever it answers: it returns only once the thread
 * tore all down and left the module's code, however long that takes, as while the system's Options
 * menu stays open over a hooked save. Without the flag no thread of this load runs: the start made
 * none, as the flag stays until the stop joined the thread.
 */
int module_stop(size_t args, void *argp)
{
    (void)args;
    (void)argp;
    launcher_flag flag = 0;
    enum launcher_find find = LAUNCHER_FIND_FAILED;
    uint64_t waited = 0;
    for (;;)
    {
        if (find == LAUNCHER_FIND_FAILED)
        {
            find = launcher_flag_find(&flag);
            if (find == LAUNCHER_FIND_FOUND)
            {
                launcher_flag_set(flag, LAUNCHER_FLAG_STOP);
            }
        }
        const uint64_t pattern = find == LAUNCHER_FIND_FOUND ? launcher_flag_pattern(flag) : 0;
        switch (launcher_stop_rule(find, pattern))
        {
        case LAUNCHER_STOP_NOTHING:
            return SYS_PRX_STOP_OK;
        case LAUNCHER_STOP_JOIN:
        {
            uint64_t exit_code = 0;
            if (sysThreadJoin(pattern & LAUNCHER_FLAG_THREAD_BITS, &exit_code) != 0)
            {
                // Only when the start could not put the id in. The thread is past its last mark,
                // so a moment covers what it still runs of the module's code.
                csu_log("stop: the launcher's thread not joined");
                sysUsleep(kHandlerGraceMicroseconds);
            }
            launcher_flag_drop(flag);
            return SYS_PRX_STOP_OK;
        }
        default:
            // Looked at, not waited on: the thread gives its own hold up as it ends, which lv2
            // refuses while anyone waits on the flag. A find that failed is tried again.
            sysUsleep(kStopPollMicroseconds);
            waited += kStopPollMicroseconds;
            if (waited == TEARDOWN_REPORT_MICROSECONDS)
            {
                csu_log("stop waits long for the teardown");
            }
            break;
        }
    }
}
