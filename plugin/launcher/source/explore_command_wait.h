// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Handing explore_plugin's command runner a command once it is free, and how long a wait on
 * explore_plugin lasts.
 */

#ifndef CSU_EXPLORE_COMMAND_WAIT_H
#define CSU_EXPLORE_COMMAND_WAIT_H

/**
 * @name How long a wait on explore_plugin lasts
 * A check every 0.1 s, at most 2 s.
 * @{
 */
#define EXPLORE_WAIT_MICROSECONDS 100000
#define EXPLORE_WAIT_ROUNDS 20
/** @} */

/**
 * Hands explore_plugin a command, waiting while its runner is busy with another: the runner takes
 * one command at a time, and refuses the next until it is done with the one before. From the
 * launcher's thread, as it blocks for up to 2 s.
 * @param command a text that stays, as for explore_command (explore_command.h)
 * @return 1 when explore_plugin took it; 0 when its runner stayed busy
 */
int explore_command_wait(const char *command);

#endif
