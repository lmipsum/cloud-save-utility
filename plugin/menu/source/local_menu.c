// SPDX-License-Identifier: GPL-3.0-or-later
#include "local_menu.h"

#include "batch_menu.h"
#include "destination_user.h"
#include "csu_log.h"
#include "upload_query.h"

/**
 * Where the target's save is: the logged-in user's saves, or a USB device's.
 * @return 0 when its folder is neither
 */
static int target_source(const menu_target *target, destination *source)
{
    destination user;
    if (!destination_of_savedata(menu_target_field(target, ROW_INDEX_RECORD_FIELD_LOCAL_FOLDER),
                                 source))
    {
        return 0;
    }
    return source->kind == DESTINATION_USB ||
           (destination_current_user(&user) && source->number == user.number);
}

enum menu_end local_menu_run(int view, const menu_target *target)
{
    destination source;
    if (!target_source(target, &source))
    {
        csu_log("save of no place a copy takes");
        return MENU_END_CLOSE;
    }
    const char action = menu_target_field(target, ROW_INDEX_RECORD_FIELD_LOCAL_ACTION)[0];
    if (action == ROW_INDEX_RECORD_LOCAL_COPY)
    {
        return batch_menu_upload_save(
            view, &source, menu_target_field(target, ROW_INDEX_RECORD_FIELD_SAVE_NAME),
            menu_target_field(target, ROW_INDEX_RECORD_FIELD_LOCAL_DEVICE));
    }
    if (action == ROW_INDEX_RECORD_LOCAL_COPY_MULTIPLE)
    {
        return batch_menu_upload(
            view, &source,
            upload_query(&source, menu_target_field(target, ROW_INDEX_RECORD_FIELD_LOCAL_QUERY)),
            menu_target_field(target, ROW_INDEX_RECORD_FIELD_LOCAL_DEVICE));
    }
    return MENU_END_CLOSE;
}
