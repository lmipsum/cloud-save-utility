// SPDX-License-Identifier: GPL-3.0-or-later
// The system's queries of the Saved Data Utility for PS3 saves that the app's XMB lists and the
// save menu both use, as the system has them (the same on 4.82 and 4.88). C and C++ include it
// alike.

#ifndef CSU_SDU_QUERIES_H
#define CSU_SDU_QUERIES_H

// The storage media of a kind that hold PS3 saves, as category_game.xml's Table sdps3 asks for
// them: its query's start, then the order and the condition of the media present with data on
// them.
#define SDU_STORAGE_MEDIA_QUERY                                                                    \
    "xcb://localhost/query?table=MMS_MEDIA_TYPE_SYSTEM&subclass=x-xcb/storagemedia-sdps3&sort=+"   \
    "StorageMedia:StorageMedia.sortOrder"
#define SDU_MEDIA_PRESENT                                                                          \
    "&genre=Game&cond=Ae+StorageMedia:StorageMedia.stat.mediaStatus %xCB_MEDIA_INSERTED"
#define SDU_MEDIA_WITH_DATA "+Ae+StorageMedia:StorageMedia.mediaFormat %xCB_MEDIA_FORMAT_DATA"

// The Memory Stick, SD and CompactFlash cards (category_game.xml's ms_, sd_ and cf_connection).
#define SDU_MEMORY_STICKS_QUERY                                                                    \
    SDU_STORAGE_MEDIA_QUERY SDU_MEDIA_PRESENT                                                      \
        "+Ae+StorageMedia:StorageMedia.deviceType %xCB_DEVICE_TYPE_MS+AGL+StorageMedia:"           \
        "StorageMedia.type %xCB_MEDIA_TYPE_MS_STD %xCB_MEDIA_TYPE_MS_IOX" SDU_MEDIA_WITH_DATA
#define SDU_SD_CARDS_QUERY                                                                         \
    SDU_STORAGE_MEDIA_QUERY SDU_MEDIA_PRESENT                                                      \
        "+Ae+StorageMedia:StorageMedia.deviceType %xCB_DEVICE_TYPE_SD" SDU_MEDIA_WITH_DATA
#define SDU_CF_CARDS_QUERY                                                                         \
    SDU_STORAGE_MEDIA_QUERY SDU_MEDIA_PRESENT                                                      \
        "+Ae+StorageMedia:StorageMedia.deviceType %xCB_DEVICE_TYPE_CF" SDU_MEDIA_WITH_DATA
// The USB mass storage devices, newest last (category_game.xml's mass_connection, and
// ps3_savedata_plugin's own query of them, 0x75ad0).
#define SDU_USB_DEVICES_QUERY                                                                      \
    SDU_STORAGE_MEDIA_QUERY                                                                        \
    "+StorageMedia:StorageMedia.timeInserted" SDU_MEDIA_PRESENT                                    \
    "+AGL+StorageMedia:StorageMedia.deviceType %xCB_DEVICE_TYPE_USBMASS "                          \
    "%xCB_DEVICE_TYPE_USBWM"                                                                       \
    "+An+StorageMedia:StorageMedia.deviceType %xCB_DEVICE_TYPE_ETHER" SDU_MEDIA_WITH_DATA

// The saves on this PS3, in the order the user chose in the utility, 2048 at most: all of them
// (category_game.xml's data_connection), and the logged-in user's, as the utility lists them to
// choose several from (ps3_savedata_plugin's own query for its selection_src_dialog, 0x706e0).
#define SDU_SAVES_ORDER "ssort=root.sort_selected.savedata_ps3_all"
#define SDU_SAVES_QUERY "xcb://localhost/query?limit=2048&" SDU_SAVES_ORDER
#define SDU_USER_SAVES_QUERY                                                                       \
    "xcb://localhost/query?" SDU_SAVES_ORDER "&cond=Ap+Ps3SaveData:Common.dirPath "                \
    "%xUserHomeDir/savedata+Ae+Ps3SaveData:Common.owner %xUserId&limit=2048"

#endif
