// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A launcher round's one pass over CSU_TMP_DIR (round_files_rule.h).
 */

#ifndef CSU_ROUND_FILES_H
#define CSU_ROUND_FILES_H

#include "round_files_rule.h"

/**
 * On the launcher's thread, at a round's start: reads the folder's names once. A file that comes
 * or goes later in the round is seen by the next one, as a file that came just after its look was.
 * Its own function, kept out of the round's frame: the directory entry is only needed here.
 * @param files receives what the folder has; nothing when it cannot be read
 */
void round_files_read(round_files *files);

#endif
