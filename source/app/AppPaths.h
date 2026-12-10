// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CSU_APP_PATHS_H
#define CSU_APP_PATHS_H

#include <string_view>

#include "csu_paths.h"

// APP_ID, the title ID, comes from the Makefile, which packages the app under it; the plugins know
// the install folder by CSU_APP_FOLDER, so the two must be one.
static_assert(std::string_view(APP_ID) == CSU_APP_FOLDER,
              "the Makefile's APPID is not CSU_APP_FOLDER");

/** A Google client of the user's own in the game data, which takes the place of the published one.
 */
#define CSU_CLIENT_FILE CSU_DATA_DIR "client.json"
/** There once the user was told the console lacks Cobra, so that it is told once. */
#define CSU_COBRA_NOTICE_FILE CSU_DATA_DIR "cobra_missing.txt"
/**
 * A work folder per user (Profile.h), where saves' archives and save folders wait while they move
 * (SaveArchives.h). A user's sign-in and sync state are in the user's save (ConsoleSaveStore.h).
 */
#define CSU_WORK_DIR CSU_DATA_DIR "work/"

#endif
