// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb_script.h"

#include "csu_paths.h"
#include "csu_text.h"

// A script's line, the longest an action or path of the app's needs, with room to spare.
#define LINE_ROOM 256

/** Whether a file is one a row's script may write or delete: the action and the launch request. */
static int agreed_file(const char *path)
{
    return csu_text_equals(path, CSU_ACTION_FILE) || csu_text_equals(path, CSU_LAUNCH_REQUEST);
}

const char *xmb_script_path(const char *action)
{
    size_t prefix = 0;
    if (action == NULL || !csu_text_starts_with(action, XMB_SCRIPT_ACTION_PREFIX, &prefix))
    {
        return NULL;
    }
    const char *path = action + prefix;
    size_t directory = 0;
    if (!csu_text_starts_with(path, CSU_SCRIPT_DIR, &directory) ||
        csu_text_contains(path + directory, "/"))
    {
        return NULL;
    }
    const size_t name = csu_text_length(path + directory);
    const size_t suffix = csu_text_length(CSU_SCRIPT_SUFFIX);
    if (name <= suffix || !csu_text_equals(path + directory + name - suffix, CSU_SCRIPT_SUFFIX))
    {
        return NULL;
    }
    return path;
}

/**
 * Copies the line that starts at a script's position, without its line end.
 * @return where the next line starts; NULL when the line does not fit
 */
static const char *take_line(const char *at, char *line)
{
    size_t length = 0;
    while (at[length] != '\0' && at[length] != '\n' && at[length] != '\r')
    {
        if (length + 1 >= LINE_ROOM)
        {
            return NULL;
        }
        line[length] = at[length];
        ++length;
    }
    line[length] = '\0';
    const char *next = at + length;
    while (*next == '\n' || *next == '\r')
    {
        ++next;
    }
    return next;
}

/**
 * Runs one line of a script.
 * @param log_file where "log" writes, which "logfile" sets
 * @return nonzero when the line was one the app's scripts use and it was done
 */
static int run_line(const char *line, char *log_file, const struct xmb_script_files *files)
{
    size_t command = 0;
    if (csu_text_starts_with(line, "del ", &command))
    {
        return agreed_file(line + command) && files->remove(line + command);
    }
    if (csu_text_starts_with(line, "logfile ", &command))
    {
        if (!agreed_file(line + command))
        {
            return 0;
        }
        log_file[0] = '\0';
        csu_text_append(log_file, 0, LINE_ROOM, line + command);
        return 1;
    }
    if (csu_text_starts_with(line, "log ", &command))
    {
        return log_file[0] != '\0' && files->append_line(log_file, line + command);
    }
    return 0;
}

int xmb_script_run(const char *script, const struct xmb_script_files *files)
{
    char line[LINE_ROOM];
    char log_file[LINE_ROOM];
    log_file[0] = '\0';
    const char *at = script;
    while (at != NULL && *at != '\0')
    {
        at = take_line(at, line);
        if (at == NULL || (line[0] != '\0' && !run_line(line, log_file, files)))
        {
            return 0;
        }
    }
    return at != NULL;
}
