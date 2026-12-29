// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The chooser's rows are the system's own, as the Saved Data Utility's chooser has them
 * (ps3_savedata_plugin, ELF 0x14b7c, firmware not recorded; selection_dst_dialog: Online Storage,
 * the memory cards' and the USB devices' storage media queries, then "user://localhost/others"):
 * the USB devices first, from the system's database of storage media present, whose rows
 * explore_plugin draws as the Saved Data Utility's and whose row's data tells the device's folder
 * (StorageMedia:Common.dirPath, as its push handler reads it) and title (StorageMedia:Common.title,
 * which explore_plugin hands the utility to name the device by); then the users,
 * "user://localhost/users", which explore_plugin fills with each user's name and avatar and whose
 * row's data tells its user.id. Every user of this PS3 is one the cloud's saves may go to; Online
 * Storage and the memory cards are none.
 */
#include "destination_page.h"

#include <stddef.h>
#include <stdint.h>

#include "batch_menu.h"
#include "csu_log.h"
#include "copy_place_name_rule.h"
#include "db_row_data.h"
#include "destination_user.h"
#include "list_page.h"
#include "menu_text.h"
#include "sdu_queries.h"

/** @name The users' list, a user row's key, and a USB device row's keys (see above) @{ */
#define USERS_URI "user://localhost/users"
#define USER_ID_KEY "user.id"
#define DEVICE_FOLDER_KEY "StorageMedia:Common.dirPath"
#define DEVICE_TITLE_KEY "StorageMedia:Common.title"
/** @} */

static const menu_label kPrompt = {"msg_save_destination_select", 1};

/**
 * Keeps a USB device's title in flow->chosen_device, as much as it takes, which names the device on
 * the copy's pages (copy_place_name_rule.h).
 * @param flow the open flow
 * @param title the device's title; NULL for a user's row, or a device's without one
 */
static void keep_device_title(batch_flow *flow, const char *title)
{
    copy_place_name_keep_title(flow->chosen_device, sizeof flow->chosen_device, title);
}

/**
 * X on a destination: a user's row tells its user by its data, a USB device's row its folder and
 * title.
 */
static void on_push(void *item_data, void *user, void *unused)
{
    (void)unused;
    // A question over the chooser, faded or dimmed, takes the input: the chooser's rows wait.
    batch_flow *flow = batch_flow_live(user);
    if (flow == NULL || flow->step != BATCH_STEP_DESTINATION || list_page_dialog_list(flow) == NULL)
    {
        return;
    }
    int32_t number = 0;
    const char *device = NULL;
    if (db_row_data_word(item_data, USER_ID_KEY, &number))
    {
        if (!destination_user(number, &flow->chosen))
        {
            return;
        }
    }
    else if ((device = db_row_data_text(item_data, DEVICE_FOLDER_KEY)) == NULL ||
             !destination_usb_device(device, &flow->chosen))
    {
        csu_log("destination row of no user and no USB device");
        return;
    }
    keep_device_title(flow, device != NULL ? db_row_data_text(item_data, DEVICE_TITLE_KEY) : NULL);
    batch_menu_destination_chosen(flow);
}

/** O on the chooser. */
static void on_back(void *item_data, void *user, void *unused)
{
    (void)item_data;
    (void)unused;
    batch_flow *flow = batch_flow_live(user);
    if (flow != NULL && flow->step == BATCH_STEP_DESTINATION)
    {
        batch_menu_back(flow);
    }
}

/** Opens the chooser under a prompt; NULL leaves the prompt as it is. */
static int open_chooser(batch_flow *flow, const unsigned short *prompt)
{
    flow->step = BATCH_STEP_DESTINATION;
    list_page_show_panel(flow->view, 0);
    list_page_show_counts(flow->view, NULL);
    // The system's chooser lights none of its rows: its rows' focus is not watched.
    static const list_page_dialog_keys kKeys = {on_push, on_back, NULL, NULL, NULL, NULL, NULL};
    static const char *const kUris[] = {SDU_USB_DEVICES_QUERY, USERS_URI};
    return list_page_open_dialog(flow, BATCH_DESTINATION_DIALOG, LIST_DIALOG_DESTINATIONS, kUris,
                                 sizeof kUris / sizeof kUris[0], prompt, &kKeys);
}

int destination_page_open(batch_flow *flow)
{
    return open_chooser(flow, menu_text(&kPrompt));
}

int destination_page_open_faded(batch_flow *flow)
{
    if (!open_chooser(flow, NULL))
    {
        return 0;
    }
    list_page_show_dialog(flow, 0);
    return 1;
}
