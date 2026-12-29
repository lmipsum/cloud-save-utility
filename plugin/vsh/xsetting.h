// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH's xsetting library, as the plugin modules import it by NID (stubs/xsetting/exports.yml):
 * its table of the users' settings, which webMAN-MOD reaches as xsetting_CC56EB2D (its
 * vsh/xregistry.h). Its entry 12 is GetCurrentUserNumber, which webMAN-MOD calls to find the
 * logged-in user's home folder, as ps3_savedata_plugin and explore_plugin call it (+0x30); in
 * vsh.self it returns the users' object's +4 (0x4873f8, a run-time address as vsh.self is loaded
 * where its ELF says; the firmware version is not recorded).
 */

#ifndef CSU_XSETTING_H
#define CSU_XSETTING_H

#include <stdint.h>

/** The table's entries before GetCurrentUserNumber. */
#define XSETTING_USERS_BEFORE_CURRENT 12

/** The users' settings table; only the entries used here are named. */
typedef struct
{
    void *unused[XSETTING_USERS_BEFORE_CURRENT];
    /** The logged-in user's number, as their /dev_hdd0/home/<8 digits> folder has it. */
    int32_t (*GetCurrentUserNumber)(void);
} xsetting_users_table;

/** The users' settings table. */
const xsetting_users_table *xsetting_users(void);

#endif
