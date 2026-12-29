// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A user's home is /dev_hdd0/home/<8 digits>, with its saved data in savedata; a USB device is
 * /dev_usb<3 digits>, with its saved data in PS3/SAVEDATA.
 */
#include "destination.h"

#include "console_names.h"
#include "csu_file.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "sys_prx_for_user.h"

#define USER_SAVEDATA "/savedata/"    ///< A user's saved data, after the home folder.
#define USB_SAVEDATA "/PS3/SAVEDATA/" ///< A USB device's saved data, after its folder.
#define PATH_BYTES 128                ///< Room for any destination's save folder path.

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

size_t destination_save_file(const destination *where, const char *name, const char *file,
                             char *path, size_t room)
{
    size_t length = destination_save_folder(where, name, path, room);
    if (length == 0)
    {
        return 0;
    }
    const size_t folder = length;
    length = csu_text_append(path, length, room, "/");
    length = csu_text_append(path, length, room, file);
    return length == folder + 1 + _sys_strlen(file) ? length : 0;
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
 * @param path the path
 * @param at where the digits start
 * @param count how many digits
 * @param number receives the number
 * @return 1 when all are digits; 0 when a character there is no digit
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
    const size_t at = sizeof CONSOLE_USB_DEVICE_PREFIX - 1;
    uint32_t number = 0;
    if (_sys_strncmp(root, CONSOLE_USB_DEVICE_PREFIX, at) != 0 ||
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
    uint32_t number = 0;
    destination found;
    const size_t usb_at = sizeof CONSOLE_USB_DEVICE_PREFIX - 1;
    const size_t user_at = sizeof CSU_USER_HOME_DIR - 1;
    if (_sys_strncmp(savedata, CONSOLE_USB_DEVICE_PREFIX, usb_at) == 0 &&
        digits_at(savedata, usb_at, DESTINATION_USB_DIGITS, &number))
    {
        found = (destination){DESTINATION_USB, number, NULL};
    }
    else if (_sys_strncmp(savedata, CSU_USER_HOME_DIR, user_at) == 0 &&
             digits_at(savedata, user_at, DESTINATION_USER_DIGITS, &number))
    {
        found = (destination){DESTINATION_USER, number, NULL};
    }
    else
    {
        return 0;
    }
    // The whole path, the folder exactly.
    char path[PATH_BYTES];
    if (destination_savedata_folder(&found, path, sizeof path) == 0 ||
        _sys_strcmp(savedata, path) != 0)
    {
        return 0;
    }
    *where = found;
    return 1;
}
