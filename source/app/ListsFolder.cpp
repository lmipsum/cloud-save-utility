// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/ListsFolder.h"

#include "console/Cobra.h"
#include "xmb/XmbWrite.h"

#include "csu_paths.h"

XmbPlace MakeXmbPlace(const std::string &directory)
{
    XmbPlace place;
    place.directory = directory;
    return place;
}

const XmbPlace signedOutPlace = MakeXmbPlace(CSU_SIGNED_OUT_DIR);

void OpenListsInFolder(LocalStorage &storage, const std::string &directory)
{
    WriteXmbFolder(storage, signedOutPlace,
                   MapCurrentLists(directory) ? std::string(CSU_CURRENT_DIR) : directory);
}
