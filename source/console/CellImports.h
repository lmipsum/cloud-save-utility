// SPDX-License-Identifier: GPL-3.0-or-later
// The system's game content and user information calls the app makes, which PSL1GHT has no
// imports of: their stubs are built from stubs/cellgame and stubs/celluserinfo. The names, values
// and layouts are the system's (PS3DK cell/sysutil_gamecontent.h, cell/sysutil_userinfo.h).
// PSL1GHT's own sysGame* calls import these functions from the wrong library, and must never be
// called.
#pragma once

#include <cstddef>
#include <cstdint>

/** The system module cellUserInfoGetStat() is in, for sysModuleLoad(). */
const std::uint16_t cellSysmoduleUserInfo = 0x0032;
/** The system module the cellGame calls are in, for sysModuleLoad(). */
const std::uint16_t cellSysmoduleGame = 0x003e;

const int cellGameReturnOk = 0;
/** cellGameDataCheck(): the game data is not there yet. */
const int cellGameReturnNone = 2;
const unsigned int cellGameGameTypeGameData = 3;
/** The room for a path a call returns. */
const std::size_t cellGamePathMax = 128;
/** The user who is logged in, for cellUserInfoGetStat(). */
const unsigned int cellUserIdCurrent = 0;

extern "C"
{
    /** The disk's free space and a game data's size, in kilobytes. */
    struct CellGameContentSize
    {
        int hddFreeSizeKB;
        int sizeKB;
        int sysSizeKB;
    };

    /** What cellGameCreateGameData() writes into the new game data's PARAM.SFO. */
    struct CellGameSetInitParams
    {
        char title[128];
        char titleId[10];
        char reserved0[2];
        char version[6];
        char reserved1[66];
    };

    /** A user of the console: the id that names its folder in /dev_hdd0/home, and its name. */
    struct CellUserInfoUserStat
    {
        unsigned int id;
        char name[64];
    };

    /**
     * Starts the use of a game data, which cellGameContentPermit() ends.
     * @param type cellGameGameTypeGameData
     * @param dirName the game data's folder name under /dev_hdd0/game
     * @param size receives the disk's free space and the game data's size
     * @return cellGameReturnOk, cellGameReturnNone when it is not there yet, or an error
     */
    int cellGameDataCheck(unsigned int type, const char *dirName, CellGameContentSize *size);
    /**
     * Makes the checked game data in a temporary folder, which cellGameContentPermit() moves in
     * place.
     * @param tmp_contentInfoPath receives the temporary folder, cellGamePathMax bytes
     * @param tmp_usrdirPath receives its USRDIR, cellGamePathMax bytes
     */
    int cellGameCreateGameData(CellGameSetInitParams *init, char *tmp_contentInfoPath,
                               char *tmp_usrdirPath);
    /**
     * Ends what cellGameDataCheck() started.
     * @param contentInfoPath receives the game data's folder, cellGamePathMax bytes
     * @param usrdirPath receives its USRDIR, cellGamePathMax bytes
     */
    int cellGameContentPermit(char *contentInfoPath, char *usrdirPath);
    /** Reads a user's id and name; 0 when it did. */
    int cellUserInfoGetStat(unsigned int id, CellUserInfoUserStat *stat);
}
