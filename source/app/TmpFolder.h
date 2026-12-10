// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The folder the app and its plugins leave each other their requests and states in (CSU_TMP_DIR),
 * which is the app's alone: nothing else of the system's temporary folder is ever touched.
 */
#pragma once

#include "sync/LocalStorage.h"

/**
 * Makes the folder before the app's first request there: the launcher makes it only where it runs,
 * and only once the XMB is up. One that is there already stays as it is.
 * @param storage the console's hard disk
 * @return false when it is not there
 */
bool MakeTmpFolder(LocalStorage &storage);

/**
 * Deletes the folder with everything in it, so that the uninstall leaves none of it.
 * @param storage the console's hard disk
 * @return false when it is still there
 */
bool RemoveTmpFolder(LocalStorage &storage);
