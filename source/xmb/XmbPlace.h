// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Where a set of the app's lists is for the XMB, and the files its rows reach to start the app. The
 * lists, the rows' scripts and the folder row are all written to these places, so they are one type
 * of their own, which each of them includes.
 */
#pragma once

#include "csu_paths.h"

#include <string>

/**
 * Where the XMB finds a set of the app's lists, and how its rows start the app. Only the set's
 * folder differs between the sets the app writes; every other place is the app's own, and is given
 * otherwise only where a test writes elsewhere.
 */
struct XmbPlace
{
    /**
     * The folder of the set's list files, ending in a slash: the logged-in user's save, or the
     * signed-out lists in the game data (CSU_SIGNED_OUT_DIR), both CSU_LIST_FOLDER_LENGTH bytes.
     */
    std::string directory;
    /**
     * The folder of what every user shares, ending in a slash: the folder row's own list file
     * (XmbFolderFile()), and no ICON0.PNG.
     */
    std::string sharedDirectory = CSU_XMB_DIR;
    /** The folder of the rows' scripts, ending in a slash. */
    std::string scriptDirectory = CSU_SCRIPT_DIR;
    /** The file a row's script writes its action to before it starts the app. */
    std::string actionFile = CSU_ACTION_FILE;
    /**
     * The file a row's script writes to have the launcher plugin, which waits for it, start the
     * app.
     */
    std::string launchRequest = CSU_LAUNCH_REQUEST;
    /** The app's picture of the cloud, which its Cloud Storage row shows. */
    std::string cloudIcon = CSU_CLOUD_PICTURE;
    /** The app's picture of its folder, which its row in the Game column shows. */
    std::string folderIcon = CSU_FOLDER_PICTURE;
    /** The file the launcher plugin keeps the view in (ParseXmbView()). */
    std::string viewFile = CSU_VIEW_FILE;
};
