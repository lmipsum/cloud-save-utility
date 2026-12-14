// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The keys of a PS3 save's attributes in the system's database, as ps3_savedata_plugin asks for
 * them in its queries and reads them off its rows.
 */

#ifndef CSU_SAVEDATA_KEYS_H
#define CSU_SAVEDATA_KEYS_H

#define SAVEDATA_KEY_OWNER "Ps3SaveData:Common.owner"
#define SAVEDATA_KEY_DIR_PATH "Ps3SaveData:Common.dirPath"
#define SAVEDATA_KEY_FILE_NAME "Ps3SaveData:Common.fileName"
#define SAVEDATA_KEY_SIZE "Ps3SaveData:Common.size"
#define SAVEDATA_KEY_STATUS "Ps3SaveData:Common.stat.contentsStatus"
#define SAVEDATA_KEY_ATTRIBUTE "Ps3SaveData:Ps3SaveData.attribute"
#define SAVEDATA_KEY_BROKEN "Ps3SaveData:Ps3SaveData.broken"
#define SAVEDATA_KEY_TIME_MODIFIED "Ps3SaveData:Ps3SaveData.timeModified"
#define SAVEDATA_KEY_SUBTITLE "Ps3SaveData:Ps3SaveData.subTitle"
#define SAVEDATA_KEY_DETAIL "Ps3SaveData:Ps3SaveData.detail"

#endif
