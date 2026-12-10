// SPDX-License-Identifier: GPL-3.0-or-later
// A user's home is /dev_hdd0/home/<8 digits>, with its saved data in savedata; a USB device is
// /dev_usb<3 digits>, with its saved data in PS3/SAVEDATA.
#include "destination.h"

#include "csu_plugin_paths.h"
#include "console_names.h"
#include "csu_file.h"
#include "csu_text.h"

#define USER_SAVEDATA "/savedata/"
#define USB_SAVEDATA "/PS3/SAVEDATA/"
#define PATH_BYTES 128

size_t destination_root(const destination *where, char *path, size_t room)
{
    if (where->kind == DESTINATION_USB)
    {
        const size_t length = csu_text_append(path, 0, room, CONSOLE_USB_DEVICE_PREFIX);
        return csu_text_put_decimal(path, length, room, where->number, DESTINATION_USB_DIGITS);
    }
    size_t length = csu_text_append(path, 0, room, CSU_USER_HOME_DIR);
    return csu_text_put_decimal(path, length, room, where->number, DESTINATION_USER_DIGITS);
}

size_t destination_save_folder(const destination *where, const char *name, char *path, size_t room)
{
    if (where->kind == DESTINATION_CLOUD)
    {
        path[0] = '\0';
        return 0;
    }
    size_t length = destination_root(where, path, room);
    length = csu_text_append(path, length, room,
                             where->kind == DESTINATION_USB ? USB_SAVEDATA : USER_SAVEDATA);
    return csu_text_append(path, length, room, name);
}

size_t destination_savedata_folder(const destination *where, char *path, size_t room)
{
    const size_t length = destination_save_folder(where, "", path, room);
    if (length == 0)
    {
        return 0;
    }
    path[length - 1] = '\0';
    return length - 1;
}

int destination_has_save(const destination *where, const char *name)
{
    // The cloud has the saves the app's row index lists, as the app last listed them.
    if (where->kind == DESTINATION_CLOUD)
    {
        return where->saves != NULL && save_batch_index(where->saves, name) < where->saves->count;
    }
    char path[PATH_BYTES];
    destination_save_folder(where, name, path, sizeof path);
    return csu_file_exists(path);
}

/**
 * The number a folder's path has at a place: its digits there, of a count.
 * @return 0 when a character there is no digit
 */
static int digits_at(const char *path, size_t at, int count, uint32_t *number)
{
    *number = 0;
    for (int i = 0; i < count; ++i)
    {
        const char digit = path[at + (size_t)i];
        if (digit < '0' || digit > '9')
        {
            return 0;
        }
        *number = *number * 10 + (uint32_t)(digit - '0');
    }
    return 1;
}

int destination_usb_device(const char *root, destination *where)
{
    size_t at = 0;
    uint32_t number = 0;
    if (!csu_text_starts_with(root, CONSOLE_USB_DEVICE_PREFIX, &at) ||
        !digits_at(root, at, DESTINATION_USB_DIGITS, &number) ||
        root[at + DESTINATION_USB_DIGITS] != '\0')
    {
        return 0;
    }
    *where = (destination){DESTINATION_USB, number, NULL};
    return 1;
}

int destination_of_savedata(const char *savedata, destination *where)
{
    size_t at = 0;
    uint32_t number = 0;
    destination found;
    if (csu_text_starts_with(savedata, CONSOLE_USB_DEVICE_PREFIX, &at) &&
        digits_at(savedata, at, DESTINATION_USB_DIGITS, &number))
    {
        found = (destination){DESTINATION_USB, number, NULL};
    }
    else if (csu_text_starts_with(savedata, CSU_USER_HOME_DIR, &at) &&
             digits_at(savedata, at, DESTINATION_USER_DIGITS, &number))
    {
        found = (destination){DESTINATION_USER, number, NULL};
    }
    else
    {
        return 0;
    }
    // The whole path, the folder exactly.
    char path[PATH_BYTES];
    const size_t length = destination_savedata_folder(&found, path, sizeof path);
    size_t i = 0;
    for (; i < length && savedata[i] == path[i]; ++i)
    {
    }
    if (length == 0 || i != length || savedata[i] != '\0')
    {
        return 0;
    }
    *where = found;
    return 1;
}
