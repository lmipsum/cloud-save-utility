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

#endif
