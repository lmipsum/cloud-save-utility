// SPDX-License-Identifier: GPL-3.0-or-later
#include "kept_saves.h"

#include <stddef.h>
#include <stdint.h>

#include "console_names.h"
#include "csu_file.h"
#include "kept_saves_rule.h"

/** Room for a save's PARAM.SFO path in a user's savedata. */
#define SFO_PATH_BYTES 128

int kept_saves_user_has(const destination *user, const char *name)
{
    // A folder without its PARAM.SFO is no save the system lists, and the app's delete does not
    // keep a save whose folder has no files.
    char path[SFO_PATH_BYTES];
    return destination_save_file(user, name, CONSOLE_PARAM_SFO_FILE, path, sizeof path) > 0 &&
           csu_file_exists(path);
}

/** kept_saves_user_has as the rule reads it, the user as its context. */
static int user_has(const char *name, const void *context)
{
    return kept_saves_user_has((const destination *)context, name);
}

uint32_t kept_saves_leave_out_user(const destination *user, save_batch *saves)
{
    return kept_saves_leave_out(saves, user_has, user);
}
