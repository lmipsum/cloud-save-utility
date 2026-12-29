// SPDX-License-Identifier: GPL-3.0-or-later
#include "explore_command_wait.h"

#include <sys/systime.h>

#include "explore_command.h"
#include "csu_log.h"

int explore_command_wait(const char *command)
{
    for (int round = 0; round < EXPLORE_WAIT_ROUNDS; ++round)
    {
        if (explore_command(command))
        {
            return 1;
        }
        sysUsleep(EXPLORE_WAIT_MICROSECONDS);
    }
    csu_log("command not taken");
    return 0;
}
