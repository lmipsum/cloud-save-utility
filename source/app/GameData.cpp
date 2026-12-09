// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/GameData.h"

#include "app/CellImports.h"
#include "app/DebugLog.h"
#include "app/Paths.h"
#include "app/SystemModule.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{
// What the game data's PARAM.SFO says besides the app's ID, which the Game Data Utility shows.
const char kDataTitle[] = "Cloud Save Utility";
const char kDataVersion[] = "01.00";
// The app's own icon, which goes into the game data as it is made.
const char kAppIcon[] = APP_DIR "../ICON0.PNG";
const char kIconName[] = "/ICON0.PNG";

/** A path a call wrote, cut at its room's end should the call have left it unended. */
std::string PathOf(char (&path)[cellGamePathMax])
{
    path[cellGamePathMax - 1] = '\0';
    return path;
}

/**
 * Makes the game data in the system's temporary folder, which the permit then moves in place: its
 * PARAM.SFO the system's, the app's icon put beside it, as the content's own files go.
 * @return false when the system did not make it
 */
bool CreateGameData(LocalStorage &storage)
{
    CellGameSetInitParams init;
    std::memset(&init, 0, sizeof init);
    // The console's C++ library offers snprintf only outside std.
    snprintf(init.title, sizeof init.title, "%s", kDataTitle);
    snprintf(init.titleId, sizeof init.titleId, "%s", CSU_APP_FOLDER);
    snprintf(init.version, sizeof init.version, "%s", kDataVersion);
    char contentInfo[cellGamePathMax] = "";
    char usrdir[cellGamePathMax] = "";
    const int created = cellGameCreateGameData(&init, contentInfo, usrdir);
    if (created != cellGameReturnOk)
    {
        debugPrintf("CreateGameData: the system answered %08x\n",
                    static_cast<unsigned int>(created));
        return false;
    }
    // Without its icon the game data works all the same; the utility then shows a blank one.
    std::string icon;
    if (!storage.Read(kAppIcon, icon) || !storage.Write(PathOf(contentInfo) + kIconName, icon))
    {
        debugPrintf("CreateGameData: the game data is made without its icon\n");
    }
    return true;
}
} // namespace

bool OpenGameData(LocalStorage &storage)
{
    const SystemModule module(cellSysmoduleGame);
    if (!module.Loaded())
    {
        debugPrintf("OpenGameData: the system's game content module cannot be loaded\n");
        return false;
    }
    CellGameContentSize size = {0, 0, 0};
    const int checked = cellGameDataCheck(cellGameGameTypeGameData, CSU_DATA_FOLDER, &size);
    if (checked != cellGameReturnOk && checked != cellGameReturnNone)
    {
        debugPrintf("OpenGameData: the check answered %08x\n", static_cast<unsigned int>(checked));
        return false;
    }
    const bool ready = checked == cellGameReturnOk || CreateGameData(storage);
    // A check that passed is always followed by the permit, which ends it, even when nothing
    // was made.
    char contentInfo[cellGamePathMax] = "";
    char usrdir[cellGamePathMax] = "";
    const int permitted = cellGameContentPermit(contentInfo, usrdir);
    if (!ready || permitted != cellGameReturnOk)
    {
        debugPrintf("OpenGameData: the permit answered %08x\n",
                    static_cast<unsigned int>(permitted));
        return false;
    }
    // The plugins know the folder by CSU_DATA_DIR alone.
    const std::string directory = PathOf(usrdir) + "/";
    if (directory != CSU_DATA_DIR)
    {
        debugPrintf("OpenGameData: the system opened %s\n", directory.c_str());
        return false;
    }
    return true;
}
