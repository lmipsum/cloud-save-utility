// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The ended flows' files a launcher round finds in CSU_TMP_DIR (batch_ended.h), listed from one
 * pass over the folder: the round frees the seen ones and marks the ended ones seen from the list,
 * rather than passing over the folder once for each stem.
 */

#ifndef CSU_BATCH_ENDED_RULE_H
#define CSU_BATCH_ENDED_RULE_H

#include <stdint.h>

#include "csu_paths.h"

/**
 * @name The file names' stems after CSU_TMP_DIR
 * A file is being written, ended, or seen by a round; the flow's address in hex follows the stem.
 * @{
 */
#define BATCH_ENDED_WRITING_STEM "batch_writing_"
#define BATCH_ENDED_STEM "batch_ended_"
#define BATCH_ENDED_SEEN_STEM "batch_seen_"
/** @} */
/** Room, in bytes, for the longest such file's path with its NUL. */
#define BATCH_ENDED_PATH_BYTES 64
/**
 * Room, in bytes, for the longest name in CSU_TMP_DIR whose path fits, with its NUL: a longer name
 * is no round's file.
 */
#define BATCH_ENDED_NAME_BYTES (BATCH_ENDED_PATH_BYTES - (sizeof CSU_TMP_DIR - 1))
/**
 * The names of a stem one list holds. One flow ends at a time, so a round finds one or two; should
 * there be more, the round passes over the folder for the rest (batch_ended_round_listed).
 */
#define BATCH_ENDED_LISTED_MAX 4

/** The names of one stem's files, in the order the folder gave them. */
typedef struct
{
    char names[BATCH_ENDED_LISTED_MAX][BATCH_ENDED_NAME_BYTES];
    /** How many of names are filled. */
    uint8_t count;
    /** Whether a name was left out for want of room. */
    uint8_t left_out;
} batch_ended_names;

/** A round's files: those an earlier round saw, and those that ended since. */
typedef struct
{
    batch_ended_names seen;  ///< The files an earlier round saw: freed in this round.
    batch_ended_names ended; ///< The files that ended since: marked seen in this round.
} batch_ended_listing;

/**
 * Starts a listing with no names.
 * @param listing the listing to clear
 */
void batch_ended_listing_clear(batch_ended_listing *listing);

/**
 * Notes a name of CSU_TMP_DIR's in its stem's list, when it is a seen or an ended flow's file
 * whose path fits; a flow's file being written is no round's yet. When the stem's list is full,
 * the name is left out and the list marked so.
 * @param listing the round's listing
 * @param name a file name the folder gave, NUL-ended
 * @return 1 when it is such a file, listed or left out; else 0
 */
int batch_ended_listing_note(batch_ended_listing *listing, const char *name);

#endif
