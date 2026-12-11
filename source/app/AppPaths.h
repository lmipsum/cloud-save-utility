// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

#include "csu_paths.h"

// APP_ID, the title ID, comes from the Makefile, which packages the app under it; the plugins know
// the install folder by CSU_APP_FOLDER, so the two must be one.
static_assert(std::string_view(APP_ID) == CSU_APP_FOLDER,
              "the Makefile's APPID is not CSU_APP_FOLDER");

/** Optional: a Google client of the user's own, used instead of the published one when complete. */
#define CSU_CLIENT_FILE CSU_DATA_DIR "client.json"
/** The published Google client, as last fetched (PublishedClient.h). */
#define CSU_PUBLISHED_CLIENT_FILE CSU_DATA_DIR "published_client.json"
/** What the folder pictures were made from, beside them (FolderIcons.h). */
#define CSU_FOLDER_ICONS_STAMP CSU_XMB_DIR "folder_icons.stamp"
/** The app's program, which a new version replaces. */
#define CSU_APP_PROGRAM CSU_APP_DIR "EBOOT.BIN"
/** There once the user was told the console lacks Cobra, so that it is told once. */
#define CSU_COBRA_NOTICE_FILE CSU_DATA_DIR "cobra_missing.txt"
/**
 * A work folder per user (Profile.h), where saves' archives and save folders wait while they move
 * (SaveArchives.h). A user's sign-in and sync state are in the user's save (ConsoleSaveStore.h).
 */
#define CSU_WORK_DIR CSU_DATA_DIR "work/"
