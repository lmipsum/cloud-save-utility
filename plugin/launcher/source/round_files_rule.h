// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What a launcher round finds in CSU_TMP_DIR: the requests and states it serves, and the ended
 * flows' files. One pass over the folder answers them all (round_files.h); a look at each file,
 * plus two passes for the flows, would cost a round about ten looks at the disk.
 */

#ifndef CSU_ROUND_FILES_RULE_H
#define CSU_ROUND_FILES_RULE_H

#include <stdint.h>

#include "batch_ended_rule.h"

/** The files of CSU_TMP_DIR a round asks after. */
enum round_file
{
    /** The save menu's view asks to be unloaded (CSU_MENU_RELEASE). */
    ROUND_FILE_MENU_RELEASE,
    /** A row or the save menu asks for the app (CSU_LAUNCH_REQUEST). */
    ROUND_FILE_LAUNCH,
    /** Recovery is asked for (CSU_MENU_REFOCUS). */
    ROUND_FILE_MENU_REFOCUS,
    /** The app's bar asks for O's "Cancel" (CSU_CANCEL_HINT_REQUEST). */
    ROUND_FILE_CANCEL_HINT,
    /** The app's results (CSU_NOTIFY_REQUEST). */
    ROUND_FILE_NOTIFY,
    /** The saves the app downloaded (CSU_REGISTER_REQUEST; save_register.h). */
    ROUND_FILE_REGISTER,
    /** A register request being taken (CSU_REGISTER_TAKING; save_register.h). */
    ROUND_FILE_REGISTER_TAKING,
    /** The app's uninstall asks (CSU_UNINSTALL_REQUEST). */
    ROUND_FILE_UNINSTALL,
    /** The number of round files; a bit of present each. */
    ROUND_FILE_COUNT
};

/** What one pass over the folder found: on the launcher thread's stack, for its round. */
typedef struct
{
    /** A bit for each round_file there. */
    uint32_t present;
    /** The ended flows' files the pass saw (batch_ended_rule.h). */
    batch_ended_listing batch;
} round_files;

/** Starts with nothing found, as when the folder cannot be read. */
void round_files_clear(round_files *files);

/** Notes a name the folder has: a request's, an ended flow's file's, or another, left alone. */
void round_files_note(round_files *files, const char *name);

/** Whether the folder had a file as the round read it. */
int round_files_has(const round_files *files, enum round_file file);

#endif
