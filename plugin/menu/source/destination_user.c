// SPDX-License-Identifier: GPL-3.0-or-later
// A user is a destination when their home folder is there (destination.h). The chooser's rows and
// names are the system's own (destination_page.c).
#include "destination_user.h"

#include "csu_file.h"
#include "xsetting.h"

#define PATH_BYTES 128

int destination_current_user(destination *where)
{
    const int32_t current = xsetting_users()->GetCurrentUserNumber();
    *where = (destination){DESTINATION_USER, current > 0 ? (uint32_t)current : 0, NULL};
    return current > 0;
}

int destination_user(int32_t number, destination *where)
{
    if (number < DESTINATION_USER_FIRST || number > DESTINATION_USER_LAST)
    {
        return 0;
    }
    *where = (destination){DESTINATION_USER, (uint32_t)number, NULL};
    char path[PATH_BYTES];
    destination_root(where, path, sizeof path);
    return csu_file_exists(path);
}
