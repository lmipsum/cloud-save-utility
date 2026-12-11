// SPDX-License-Identifier: GPL-3.0-or-later
#include "save_register.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <sys/systime.h>

#include "csu_file.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "explore_command_wait.h"
#include "explore_query.h"
#include "save_folder_name.h"
#include "sys_prx_for_user.h"
#include "vsh_types.h"

/** Far more than one run of the app downloads; what lies beyond is left out. */
#define REQUEST_MAX_BYTES (64 * 1024)
/** The commands one round sends: each waits for explore_plugin, and Triangle waits for the round.
 */
#define COMMANDS_PER_ROUND 4
/**
 * A pause after each command taken, so that the system writes its database for one folder before
 * the runner is handed the next.
 */
#define PACE_MICROSECONDS 100000
/**
 * A folder whose command explore_plugin does not take in this many rounds is given up, so that a
 * runner that stays busy does not hold up the rest for good.
 */
#define REFUSALS_MAX 3
/**
 * @name The only folders registered: /dev_hdd0/home/<user, 8 digits>/savedata/<save name>
 * These are the folders the app downloads into, so the command never names another place.
 * @{
 */
#define FOLDER_USER_DIGITS 8
#define FOLDER_SAVEDATA "/savedata/"
/** @} */
/**
 * @name The command's text before and after the folder
 * @{
 */
#define COMMAND_START "metagen_sync directory "
#define COMMAND_END " 1"
/** @} */
/** How much of a refused line the log shows, its note and NUL among them. */
#define LOGGED_LINE_BYTES 96

/**
 * Logs a line of the request, which is not NUL-ended, after a note.
 * @param note the note, NUL-ended
 * @param line the line
 * @param length the line's bytes
 */
static void log_line(const char *note, const char *line, uint32_t length)
{
    char text[LOGGED_LINE_BYTES];
    size_t used = csu_text_append(text, 0, sizeof text, note);
    // As much of the line as fits with the NUL.
    const size_t room = sizeof text - 1 - used;
    const size_t part = length < room ? length : room;
    _sys_memcpy(text + used, line, part);
    used += part;
    text[used] = '\0';
    csu_log(text);
}

/**
 * Whether a text follows at a line's offset.
 * @param line the line, not NUL-ended
 * @param length the line's bytes
 * @param at the offset; moves past the text when it follows, else past what matched of it
 * @param text the text, NUL-ended
 */
static int take_text(const char *line, uint32_t length, uint32_t *at, const char *text)
{
    for (size_t i = 0; text[i] != '\0'; ++i, ++*at)
    {
        if (*at >= length || line[*at] != text[i])
        {
            return 0;
        }
    }
    return 1;
}

/**
 * Whether a line is exactly a save folder of a user's savedata, and nothing else.
 * @param line the line, not NUL-ended
 * @param length the line's bytes
 */
static int folder_valid(const char *line, uint32_t length)
{
    uint32_t at = 0;
    if (!take_text(line, length, &at, CSU_USER_HOME_DIR))
    {
        return 0;
    }
    for (int i = 0; i < FOLDER_USER_DIGITS; ++i, ++at)
    {
        if (at >= length || line[at] < '0' || line[at] > '9')
        {
            return 0;
        }
    }
    return take_text(line, length, &at, FOLDER_SAVEDATA) &&
           save_folder_name_valid(line + at, length - at);
}

/**
 * Whether a line of the batch came before it too; every line before it ends in '\n'.
 * @param batch the batch
 * @param start the line's offset in the batch
 * @param length the line's bytes
 */
static int seen_before(const char *batch, uint32_t start, uint32_t length)
{
    for (uint32_t at = 0; at < start;)
    {
        uint32_t end = at;
        while (batch[end] != '\n')
        {
            ++end;
        }
        if (end - at == length && _sys_memcmp(batch + at, batch + start, length) == 0)
        {
            return 1;
        }
        at = end + 1;
    }
    return 0;
}

/**
 * Takes the app's request. It is renamed first, so that what the app adds from then on goes to a
 * new request rather than into a file being read; a renamed one left by a shutdown during its batch
 * is taken first. Its whole lines go onto the VSH's heap, as they may be too many for the thread's
 * stack; the renamed file stays until its batch is done.
 * @param registry the state, which holds the batch then
 * @return 1 when a batch is held; 0 when there is none, or nothing whole in it
 */
static int take_request(save_register *registry)
{
    CellFsStat status;
    if (cellFsStat(CSU_REGISTER_TAKING, &status) != 0 &&
        (cellFsRename(CSU_REGISTER_REQUEST, CSU_REGISTER_TAKING) != 0 ||
         cellFsStat(CSU_REGISTER_TAKING, &status) != 0))
    {
        return 0;
    }
    const uint64_t bytes = status.st_size < REQUEST_MAX_BYTES ? status.st_size : REQUEST_MAX_BYTES;
    char *batch = (char *)vsh_new((unsigned int)bytes + 1);
    if (batch == NULL)
    {
        // Kept for the next round, when the heap may have room again.
        return 0;
    }
    const int64_t read = csu_read_file(CSU_REGISTER_TAKING, batch, bytes + 1);
    // A line the app wrote ends in '\n'; one cut short by the size limit would name another folder.
    uint32_t whole = 0;
    for (int64_t i = 0; i < read; ++i)
    {
        if (batch[i] == '\n')
        {
            whole = (uint32_t)i + 1;
        }
    }
    if (whole == 0)
    {
        vsh_delete(batch);
        cellFsUnlink(CSU_REGISTER_TAKING);
        return 0;
    }
    registry->batch = batch;
    registry->length = whole;
    registry->next = 0;
    registry->refusals = 0;
    return 1;
}

/**
 * Hands explore_plugin the command that registers a folder, written in the slot the command taken
 * last is not in.
 * @param registry the state
 * @param folder a line that folder_valid took, so the command fits its slot
 * @param length the line's bytes
 * @return 1 when explore_plugin took it, else 0
 */
static int send_command(save_register *registry, const char *folder, uint32_t length)
{
    char *command = registry->commands[registry->slot];
    size_t used = csu_text_append(command, 0, SAVE_REGISTER_COMMAND_BYTES, COMMAND_START);
    const size_t room = SAVE_REGISTER_COMMAND_BYTES - 1 - used;
    const size_t part = length < room ? length : room;
    _sys_memcpy(command + used, folder, part);
    used += part;
    command[used] = '\0';
    csu_text_append(command, used, SAVE_REGISTER_COMMAND_BYTES, COMMAND_END);
    if (!explore_command_wait(command))
    {
        return 0;
    }
    registry->slot = (registry->slot + 1) % SAVE_REGISTER_SLOTS;
    return 1;
}

/**
 * Registers one line's folder, unless it is no save folder or came before in the batch.
 * @param registry the state; its refusals count a command not taken
 * @param line the line, in the batch
 * @param length the line's bytes
 * @param sent counts the commands taken
 * @return 1 when the line is done with; 0 when its command was not taken, to be tried again in the
 *         next round
 */
static int register_line(save_register *registry, const char *line, uint32_t length, int *sent)
{
    if (!folder_valid(line, length))
    {
        log_line("not a save folder: ", line, length);
        return 1;
    }
    if (seen_before(registry->batch, (uint32_t)(line - registry->batch), length))
    {
        return 1;
    }
    if (send_command(registry, line, length))
    {
        ++*sent;
        sysUsleep(PACE_MICROSECONDS);
        return 1;
    }
    if (++registry->refusals < REFUSALS_MAX)
    {
        return 0;
    }
    log_line("save not registered: ", line, length);
    return 1;
}

void save_register_init(save_register *registry)
{
    registry->batch = NULL;
    registry->length = 0;
    registry->next = 0;
    registry->refusals = 0;
    registry->slot = 0;
}

int save_register_waiting(const save_register *registry, int request_there)
{
    return registry->batch != NULL || request_there;
}

void save_register_round(save_register *registry)
{
    if (registry->batch == NULL && !take_request(registry))
    {
        return;
    }
    int sent = 0;
    while (registry->next < registry->length && sent < COMMANDS_PER_ROUND)
    {
        const char *line = registry->batch + registry->next;
        uint32_t length = 0;
        while (line[length] != '\n')
        {
            ++length;
        }
        if (!register_line(registry, line, length, &sent))
        {
            return;
        }
        registry->refusals = 0;
        registry->next += length + 1;
    }
    if (registry->next >= registry->length)
    {
        vsh_delete(registry->batch);
        registry->batch = NULL;
        cellFsUnlink(CSU_REGISTER_TAKING);
    }
}
