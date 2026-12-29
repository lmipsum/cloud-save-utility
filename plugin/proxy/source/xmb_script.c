// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb_script.h"

#include "csu_paths.h"
#include "csu_text.h"
#include "sys_prx_for_user.h"

/** A script line's bytes: the longest an action or path of the app's needs, with room to spare. */
#define LINE_ROOM 256

/** Whether a file is one a row's script may write or delete: the action and the launch request. */
static int agreed_file(const char *path)
{
    return _sys_strcmp(path, CSU_ACTION_FILE) == 0 || _sys_strcmp(path, CSU_LAUNCH_REQUEST) == 0;
}

const char *xmb_script_path(const char *action)
{
    const size_t prefix = sizeof XMB_SCRIPT_ACTION_PREFIX - 1;
    if (action == NULL || _sys_strncmp(action, XMB_SCRIPT_ACTION_PREFIX, prefix) != 0)
    {
        return NULL;
    }
    const char *path = action + prefix;
    const size_t directory = sizeof CSU_SCRIPT_DIR - 1;
    if (_sys_strncmp(path, CSU_SCRIPT_DIR, directory) != 0 ||
        csu_text_contains(path + directory, "/"))
    {
        return NULL;
    }
    const size_t name = _sys_strlen(path + directory);
    const size_t suffix = _sys_strlen(CSU_SCRIPT_SUFFIX);
    if (name <= suffix || _sys_strcmp(path + directory + name - suffix, CSU_SCRIPT_SUFFIX) != 0)
    {
        return NULL;
    }
    return path;
}

/**
 * Copies the line that starts at a script's position, without its line end.
 * @param at where the line starts
 * @param line receives the line, NUL-ended; LINE_ROOM bytes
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
 * Whether a line is a command of a word.
 * @param line the script's line
 * @param word the command's word with the space after it
 * @param command receives where the command's file starts
 */
static int is_command(const char *line, const char *word, size_t *command)
{
    *command = _sys_strlen(word);
    return _sys_strncmp(line, word, *command) == 0;
}

/**
 * Runs one line of a script.
 * @param line the line, not empty
 * @param log_file where "log" writes, which "logfile" sets; LINE_ROOM bytes
 * @param files what the commands do to the files
 * @return nonzero when the line was one the app's scripts use and it was done
 */
static int run_line(const char *line, char *log_file, const struct xmb_script_files *files)
{
    size_t command = 0;
    if (is_command(line, "del ", &command))
    {
        return agreed_file(line + command) && files->remove(line + command);
    }
    if (is_command(line, "logfile ", &command))
    {
        if (!agreed_file(line + command))
        {
            return 0;
        }
        log_file[0] = '\0';
        csu_text_append(log_file, 0, LINE_ROOM, line + command);
        return 1;
    }
    if (is_command(line, "log ", &command))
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
