// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PATHS_H
#define PATHS_H

#include <string_view>

#include "csu_paths.h"

// APP_ID, the title ID, comes from the Makefile, which packages the app under it; the plugins know
// the install folder by CSU_APP_FOLDER, so the two must be one.
static_assert(std::string_view(APP_ID) == CSU_APP_FOLDER,
              "the Makefile's APPID is not CSU_APP_FOLDER");
#define APP_DIR CSU_APP_DIR

// The app's own files in its game data: a Google client of the user's own, which takes the place of
// the published one; the note kept once the user was told the console lacks Cobra, so it is told
// once; and a work folder per user (Profile.h), where saves' archives and save folders wait while
// they move (SaveArchives.h). A user's sign-in and sync state are in the user's save
// (ConsoleSaveStore.h).
#define USER_CLIENT_FILE CSU_DATA_DIR "client.json"
#define COBRA_MISSING_TOLD CSU_DATA_DIR "cobra_missing.txt"
#define WORK_DIR CSU_DATA_DIR "work/"

#endif
