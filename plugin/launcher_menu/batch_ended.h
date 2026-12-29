// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The ended flows the launcher still has to free: a file each in CSU_TMP_DIR, named after the
 * flow's address and holding it (heap_address_file.h). A flow ends in paf's job, or in the
 * launcher's recovery, while paf's job and explore_plugin may still have a callback of the flow
 * queued. So a flow is freed only on a launcher round after the one that first saw its file: at
 * least one whole round (about 0.3 s, a round's Triangle polls in launcher.c) after it ended.
 * A file is written under a name of its own and only then renamed, so that a round never reads a
 * half-written one.
 * The rounds run on the launcher's thread; batch_ended_hand_over runs wherever the flow ends.
 */

#ifndef CSU_BATCH_ENDED_H
#define CSU_BATCH_ENDED_H

#include <stddef.h>

#include "batch_ended_rule.h"

/** Frees an ended object that a file named; called on the launcher's thread. */
typedef void (*batch_ended_free)(void *object);

/**
 * An ended object's file path: the directory, a stem and the object's address in hex.
 * @param stem one of the BATCH_ENDED_..._STEM names
 * @param object the object whose address names the file
 * @param path receives the path, NUL-ended
 * @param room path's size in bytes
 * @return the path's length; 0 when it does not fit
 */
size_t batch_ended_path(const char *stem, const void *object, char *path, size_t room);

/**
 * Hands an object over to be freed on a later round (batch_ended_round): writes its file under the
 * writing stem, then renames it to the ended stem.
 * @param object the ended object, on the VSH's heap
 * @return 1 when its file is there under the ended name; 0 when not, and no file is left
 */
int batch_ended_hand_over(const void *object);

/**
 * One launcher round: frees each object whose file an earlier round saw, then marks the files
 * that ended since as seen. A seen file that does not read back as written is deleted without a
 * free; a file still being written has another stem and is never touched. The folder is read once
 * for both steps (batch_ended_round_listed). On the launcher's thread.
 * @param size the objects' size, which their addresses must have room for on the VSH's heap
 * @param free_object frees an object of a seen file
 */
void batch_ended_round(size_t size, batch_ended_free free_object);

/**
 * batch_ended_round on the files a pass over the folder listed, as the launcher's round reads the
 * folder once for all its files. Should a list have left names out, the folder is passed over for
 * the rest of that stem, so that the round does what batch_ended_round does. On the launcher's
 * thread.
 * @param listing the files the folder had as the round read it
 * @param size the objects' size, as for batch_ended_round
 * @param free_object frees an object of a seen file
 */
void batch_ended_round_listed(const batch_ended_listing *listing, size_t size,
                              batch_ended_free free_object);

/**
 * Deletes every file of the three stems, as the console starts: the objects they named went with
 * the VSH's heap.
 */
void batch_ended_forget(void);

#endif
