// SPDX-License-Identifier: GPL-3.0-or-later
#include "copy_place_name.h"

#include <stddef.h>

#include "cloud_storage_name.h"
#include "copy_place_name_rule.h"
#include "csu_text.h"
#include "menu_text.h"
#include "utf8.h"

/** Room for a USB device's number, its digits and NUL. */
#define USB_NUMBER_BYTES (DESTINATION_USB_DIGITS + 1)

static const menu_label kPs3 = {"msg_ps3", 0};
static const menu_label kUsbDevice = {"msg_usb_id", 0};

void copy_place_name(const destination *where, const char *device, unsigned short *units,
                     size_t room)
{
    switch (copy_place_name_form(where, device))
    {
    case COPY_PLACE_CLOUD:
        utf16_from_utf8(CLOUD_STORAGE_NAME, units, room);
        break;
    case COPY_PLACE_USB_TITLE:
    {
        unsigned short title[BATCH_DEVICE_BYTES];
        utf16_from_utf8(device, title, BATCH_DEVICE_BYTES);
        menu_text_with_value(&kUsbDevice, title, units, room);
        break;
    }
    case COPY_PLACE_USB_NUMBER:
    {
        char number[USB_NUMBER_BYTES];
        number[0] = '\0';
        csu_text_put_decimal(number, 0, sizeof number, where->number, DESTINATION_USB_DIGITS);
        menu_text_with_number(&kUsbDevice, number, units, room);
        break;
    }
    default:
        utf16_copy(units, room, menu_text(&kPs3));
        break;
    }
}
