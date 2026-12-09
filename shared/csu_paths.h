// SPDX-License-Identifier: GPL-3.0-or-later
// The names and files the app and both plugin modules agree on: the app's folders, the requests and
// states they leave each other in CSU_TMP_DIRECTORY, the launcher, and the XMB lists the app
// writes and the launcher reads. C and C++ include it alike; the plugins' own names are in
// plugin/common/plugin_paths.h.

#ifndef CSU_PATHS_H
#define CSU_PATHS_H

// The installed app, as game_ext_plugin starts it (the Makefile's APPID), and its own folder.
#define CSU_GAME_DIR "/dev_hdd0/game/"
#define CSU_APP_FOLDER "CSUT00001"
#define CSU_APP_ROOT CSU_GAME_DIR CSU_APP_FOLDER
#define CSU_APP_DIR CSU_APP_ROOT "/USRDIR/"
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
// console's own folder (source/app/FolderIcons.h); when it cannot, it puts the package's there,
// which have the same names in CSU_APP_DIR.
#define CSU_CLOUD_PICTURE_NAME "cloud_folder.png"
#define CSU_CLOUD_PICTURE CSU_XMB_DIR CSU_CLOUD_PICTURE_NAME
#define CSU_FOLDER_PICTURE_NAME "utility_folder.png"
#define CSU_FOLDER_PICTURE CSU_XMB_DIR CSU_FOLDER_PICTURE_NAME
// The copies of the system's files the app changes, as they were before, for the user to put back.
#define CSU_BACKUP_DIR CSU_DATA_DIR "backups/"

// Where the app and its plugins leave each other requests and states: every file there is named
// with the prefix, so that the app's uninstall finds them.
#define CSU_TMP_DIRECTORY "/dev_hdd0/tmp"
#define CSU_TMP_PREFIX "csu_"
// A row's script and the save menu leave what the app is to do in the action file, then ask the
// launcher for the app with the launch request.
#define CSU_ACTION_FILE CSU_XMB_DIR "action.txt"
#define CSU_LAUNCH_REQUEST CSU_TMP_DIRECTORY "/csu_launch"
// The rows' scripts, a file a row, which webMAN MOD or the app's proxy runs.
#define CSU_SCRIPT_DIR CSU_XMB_DIR "scripts/"
#define CSU_SCRIPT_SUFFIX ".bat"
// The view of the saves in the cloud the user chose on the XMB; the app lists the saves so the
// next time it writes its lists.
#define CSU_VIEW_FILE CSU_XMB_DIR "view.txt"
// The notifications the launcher shows, a line each.
#define CSU_NOTIFY_REQUEST CSU_TMP_DIRECTORY "/csu_notify"
// The save folders the app downloaded, a full path and "\n" a line; the launcher registers them in
// the system's saved data list, which shows a save only once it is registered.
#define CSU_REGISTER_REQUEST CSU_TMP_DIRECTORY "/csu_register"
// There while the app's copy or delete shows its bar; the launcher gives that dialog O's "Cancel".
#define CSU_CANCEL_HINT_REQUEST CSU_TMP_DIRECTORY "/csu_cancel_hint"
// The states the running plugins keep, mostly their heap's addresses.
// The launcher's state (launcher_state.h), once the XMB is up, for paf's handlers; the uninstall
// leaves it to the launcher, which deletes it once torn down.
#define CSU_LAUNCHER_STATE CSU_TMP_DIRECTORY "/csu_launcher_state"
// The open batch (batch_flow.h), from its first page to its end, then a file of its own in
// CSU_TMP_DIRECTORY (batch_ended.h) until the launcher has freed it.
#define CSU_BATCH_OPEN CSU_TMP_DIRECTORY "/csu_batch_open"
// The save menu's query of the system's database (save_query.h), from its start until it is let
// go, as the menu module's stop waits for its worker.
#define CSU_QUERY_OPEN CSU_TMP_DIRECTORY "/csu_query_open"
// The explore_plugin entry given its menu look while the option menu is open
// (explore_menu_look.h).
#define CSU_MENU_LOOK CSU_TMP_DIRECTORY "/csu_menu_look"
// The launcher's own states, which the uninstall leaves to the launcher as CSU_LAUNCHER_STATE:
// where the VSH keeps its pad state, as the launcher found it (pad.h), and which launcher file runs
// (loaded_stamp.h), from the launcher's start until it tore down.
#define CSU_PAD_STATE CSU_TMP_DIRECTORY "/csu_pad_state"
#define CSU_LAUNCHER_LOADED CSU_TMP_DIRECTORY "/csu_launcher_loaded"

// The launcher plugin, which Cobra loads as the console starts from where the app brings it: once
// the app's folder is gone, as the app was deleted, or the app's uninstall asked with the request,
// the launcher tears all down. An update writes the plugin anew in the folder that stays.
#define CSU_LAUNCHER_FILE "csu_launcher.sprx"
#define CSU_LAUNCHER_BUNDLED CSU_PLUGIN_DIR CSU_LAUNCHER_FILE
#define CSU_UNINSTALL_REQUEST CSU_TMP_DIRECTORY "/csu_uninstall"
// The proxy the rows run through without webMAN MOD; the launcher maps idle_plugin to it where the
// app brings it, so it goes with the app.
#define CSU_PROXY_BUNDLED CSU_PLUGIN_DIR "csu_proxy.sprx"

// The XMB's lists of the app, and the app's index of their rows.
#define CSU_LIST_DIR CSU_XMB_DIR "lists/"
#define CSU_LIST_SUFFIX ".xml"
// The start of every list file's name of the app's, its folder's among them: each list name and
// stem below starts with it, as the stems are the XMB's view ids too, beside the system's own.
#define CSU_LIST_PREFIX "csu_"
#define CSU_ROWS_FILE_NAME "csu_rows.txt"
#define CSU_ROWS_FILE CSU_LIST_DIR CSU_ROWS_FILE_NAME
// The app's folder row in the Game column: its list file, the view it opens and its key, which
// make the list's address (CSU_FOLDER_LIST).
#define CSU_FOLDER_LIST_FILE "csu_folder.xml"
#define CSU_FOLDER_VIEW "csu_folder_view"
#define CSU_FOLDER_KEY "csu_folder"
#define CSU_FOLDER_LIST CSU_LIST_DIR CSU_FOLDER_LIST_FILE "#" CSU_FOLDER_VIEW "." CSU_FOLDER_KEY
// The lists of the saves in the cloud, a file a view, named by its stem, the view's sort letter
// and group letter: "csu_menu.xml" and "csu_m_<sort><group>.xml", and so on.
#define CSU_MENU_LIST_FILE "csu_menu.xml"
#define CSU_MENU_LIST_STEM "csu_m_"
#define CSU_SAVES_LIST_FILE "csu_saves.xml"
#define CSU_SAVES_LIST_STEM "csu_sa_"
#define CSU_GAMES_LIST_FILE "csu_games.xml"
#define CSU_GAMES_LIST_STEM "csu_ga_"
// The lists of the saves to choose several from: a file a view, the stem and the view's sort
// letter, then the separator and the game's ID for a game's.
#define CSU_SELECT_VIEW_STEM "csu_select_"
#define CSU_SELECT_GAME_SEPARATOR "_"

#endif
