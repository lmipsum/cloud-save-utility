// SPDX-License-Identifier: GPL-3.0-or-later
// The names and files the app and the plugin modules agree on: the app's folders, the requests and
// states they leave each other in CSU_TMP_DIR, the launcher, and the XMB lists the app
// writes and the launcher reads. C and C++ include it alike; the plugins' own names are in
// plugin/common/csu_plugin_paths.h.

#ifndef CSU_PATHS_H
#define CSU_PATHS_H

#include <assert.h>

#include "console_names.h"

// The installed app, as game_ext_plugin starts it (the Makefile's APPID), and its own folder.
#define CSU_GAME_DIR "/dev_hdd0/game/"
#define CSU_APP_FOLDER "CSUT00001"
#define CSU_APP_ROOT CSU_GAME_DIR CSU_APP_FOLDER
#define CSU_APP_DIR CSU_APP_ROOT "/USRDIR/"
// The app's icon, which the package puts beside USRDIR.
#define CSU_APP_ICON CSU_APP_DIR "../" CONSOLE_ICON_FILE
// The plugins the app brings, which stay where the package put them.
#define CSU_PLUGIN_DIR CSU_APP_DIR "plugins/"
// The app's game data, which the Game Data Utility lists: the files the app makes as it runs, which
// a reinstall keeps. Deleted there, it is made again at the app's next start; until then the app's
// lists are gone and the Game column shows no folder of the app's.
#define CSU_DATA_FOLDER CSU_APP_FOLDER "DATA"
#define CSU_DATA_DIR CSU_GAME_DIR CSU_DATA_FOLDER "/USRDIR/"
// The app's files of the XMB in its game data: the lists, the rows' scripts, a row's action, the
// user's view and the folder pictures.
#define CSU_XMB_DIR CSU_DATA_DIR "xmb/"
// The app's pictures: the cloud, which its Cloud Storage row and the overwrite question's cloud
// medium show, and its folder, which its row in the Game column shows. The app draws both on the
// console's own folder (source/xmb/FolderIcons.h); when it cannot, it puts the package's there,
// which have the same names in CSU_APP_DIR.
#define CSU_CLOUD_PICTURE_NAME "cloud_folder.png"
#define CSU_CLOUD_PICTURE CSU_XMB_DIR CSU_CLOUD_PICTURE_NAME
#define CSU_FOLDER_PICTURE_NAME "utility_folder.png"
#define CSU_FOLDER_PICTURE CSU_XMB_DIR CSU_FOLDER_PICTURE_NAME
// The copies of the system's files the app changes, as they were before, for the user to put back.
#define CSU_BACKUP_DIR CSU_DATA_DIR "backups/"

// Where the app and its plugins leave each other requests and states: a folder of the app's alone,
// which its uninstall deletes whole. The app makes it as it starts, the launcher once the XMB is
// up; a write there before either fails as any other.
#define CSU_TMP_ROOT "/dev_hdd0/tmp/csu"
#define CSU_TMP_DIR CSU_TMP_ROOT "/"
// A row's script and the save menu leave what the app is to do in the action file, then ask the
// launcher for the app with the launch request.
#define CSU_ACTION_FILE CSU_XMB_DIR "action.txt"
#define CSU_LAUNCH_REQUEST CSU_TMP_DIR "launch"
// The rows' scripts, a file a row, which webMAN MOD or the app's proxy runs.
#define CSU_SCRIPT_DIR CSU_XMB_DIR "scripts/"
#define CSU_SCRIPT_SUFFIX ".bat"
// The view of the saves in the cloud the user chose on the XMB; the app lists the saves so the
// next time it writes its lists.
#define CSU_VIEW_FILE CSU_XMB_DIR "view.txt"
// The notifications the launcher shows, a line each.
#define CSU_NOTIFY_REQUEST CSU_TMP_DIR "notify"
// The save folders the app downloaded, a full path and "\n" a line; the launcher registers them in
// the system's saved data list, which shows a save only once it is registered.
#define CSU_REGISTER_REQUEST CSU_TMP_DIR "register"
// There while the app's copy or delete shows its bar; the launcher gives that dialog O's "Cancel".
#define CSU_CANCEL_HINT_REQUEST CSU_TMP_DIR "cancel_hint"
// The states the running plugins keep, mostly their heap's addresses.
// The launcher's state (launcher_state.h), once the XMB is up, for paf's handlers; the uninstall
// leaves it to the launcher, which deletes it once torn down.
#define CSU_LAUNCHER_STATE CSU_TMP_DIR "launcher_state"
// The open batch (batch_flow.h), from its first page to its end, then a file of its own in
// CSU_TMP_DIR (batch_ended.h) until the launcher has freed it.
#define CSU_BATCH_OPEN CSU_TMP_DIR "batch_open"
// The save menu's query of the system's database (save_query.h), from its start until it is let
// go, as the menu module's stop waits for its worker.
#define CSU_QUERY_OPEN CSU_TMP_DIR "query_open"
// The explore_plugin entry given its menu look while the option menu is open
// (explore_menu_look.h).
#define CSU_MENU_LOOK CSU_TMP_DIR "menu_look"
// The launcher's own states, which the uninstall leaves to the launcher as CSU_LAUNCHER_STATE:
// where the VSH keeps its pad state, as the launcher found it (pad.h), and which launcher file runs
// (launcher_loaded_stamp.h), from the launcher's start until it tore down.
#define CSU_PAD_STATE CSU_TMP_DIR "pad_state"
#define CSU_LAUNCHER_LOADED CSU_TMP_DIR "launcher_loaded"

// The launcher plugin, which Cobra loads as the console starts from where the app brings it: once
// the app's folder is gone, as the app was deleted, or the app's uninstall asked with the request,
// the launcher tears all down. An update writes the plugin anew in the folder that stays.
#define CSU_LAUNCHER_FILE "csu_launcher.sprx"
#define CSU_LAUNCHER_BUNDLED CSU_PLUGIN_DIR CSU_LAUNCHER_FILE
#define CSU_UNINSTALL_REQUEST CSU_TMP_DIR "uninstall"
// The proxy the rows run through without webMAN MOD; the launcher maps idle_plugin to it where the
// app brings it, so it goes with the app.
#define CSU_PROXY_BUNDLED CSU_PLUGIN_DIR "csu_proxy.sprx"
// The save menu's view and its resource file, which the launcher loads as the menu opens.
#define CSU_MENU_SPRX CSU_PLUGIN_DIR "csu_menu.sprx"
#define CSU_MENU_RCO CSU_PLUGIN_DIR "csu_menu.rco"

// The XMB's lists of the app. The app's folder row in the Game column is a list file of its own in
// the game data's XMB folder, which the system's category_game.xml line names: its list file, the
// view it opens and its key, which make the list's address (CSU_FOLDER_LIST). The view and the key
// are in the XMB's names, which every list shares, so they carry the app's prefix. Its folder
// opens the menu in CSU_CURRENT_DIR, which Cobra maps to the logged-in user's lists or to the
// signed-out ones.
// How the XMB's address of a local list file starts, before the file's path.
#define CSU_XMB_URL_HOST "xmb://localhost"
#define CSU_FOLDER_LIST_FILE "folder.xml"
#define CSU_FOLDER_VIEW "csu_folder_view"
#define CSU_FOLDER_KEY "csu_folder"
#define CSU_FOLDER_LIST_PATH CSU_XMB_DIR CSU_FOLDER_LIST_FILE
#define CSU_FOLDER_LIST CSU_FOLDER_LIST_PATH "#" CSU_FOLDER_VIEW "." CSU_FOLDER_KEY
// A user's own lists are in the user's saved data of the app's, a save the system's save API alone
// writes: in /dev_hdd0/home/<user's 8 digits>/savedata/CSUT00001-DATA/, with the user's sign-in
// and sync state. A user without lists sees the shared signed-out menu in the game data. The
// folder row opens CSU_CURRENT_DIR, a folder that is no folder on the disk: Cobra maps it to the
// logged-in user's lists or to the signed-out ones (plugin/launcher/source/current_lists.h), as
// the app writes the lists and as a user logs in. Every list folder's path is as long.
#define CSU_USER_HOME_DIR "/dev_hdd0/home/"
#define CSU_USER_DIGITS 8
#define CSU_USER_SAVE_FOLDER CSU_APP_FOLDER "-DATA"
#define CSU_USER_SAVE_IN_HOME "/savedata/" CSU_USER_SAVE_FOLDER "/"
#define CSU_SIGNED_OUT_DIR CSU_XMB_DIR "signout/"
#define CSU_CURRENT_DIR CSU_XMB_DIR "current/"
#define CSU_LIST_FOLDER_LENGTH                                                                     \
    (sizeof CSU_USER_HOME_DIR - 1 + CSU_USER_DIGITS + sizeof CSU_USER_SAVE_IN_HOME - 1)
static_assert(sizeof CSU_SIGNED_OUT_DIR - 1 == CSU_LIST_FOLDER_LENGTH,
              "the signed-out folder is not as long as a user's");
static_assert(sizeof CSU_CURRENT_DIR - 1 == CSU_LIST_FOLDER_LENGTH,
              "the logged-in user's folder is not as long as a user's");
// The list files, named as the save API names a save's files (8.3, capitals, digits, '-' and '_'):
// a file a view, named by its stem, the view's sort letter and group letter in capitals:
// "MENU.XML" and "M_<sort><group>.XML", and so on, each variant as long as its list's own name.
#define CSU_LIST_SUFFIX ".XML"
#define CSU_MENU_LIST_FILE "MENU.XML"
#define CSU_MENU_LIST_STEM "M_"
#define CSU_SAVES_LIST_FILE "SAVES.XML"
#define CSU_SAVES_LIST_STEM "SA_"
#define CSU_GAMES_LIST_FILE "GAMES.XML"
#define CSU_GAMES_LIST_STEM "GA_"
// The app's index of the rows of a user's lists.
#define CSU_ROWS_FILE_NAME "ROWS.TXT"
// The lists of the saves to choose several from: a file a sort, the stem and the sort's letter in
// capitals, which holds the view of all saves and every game's. A view's id is its own stem and the
// sort's letter, then the separator and the game's ID for a game's.
#define CSU_SELECT_LIST_STEM "SELECT_"
#define CSU_SELECT_VIEW_STEM "csu_select_"
#define CSU_SELECT_GAME_SEPARATOR "_"

#endif
