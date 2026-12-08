// SPDX-License-Identifier: GPL-3.0-or-later
#include "uninstall_watch.h"

int uninstall_watch_step(uninstall_watch *watch, int installed)
{
    if (installed)
    {
        watch->seen_installed = 1;
        watch->missing_rounds = 0;
    }
    else if (watch->seen_installed && watch->missing_rounds < UNINSTALL_MISSING_ROUNDS)
    {
        ++watch->missing_rounds;
    }
    watch->uninstalled = watch->uninstalled || watch->missing_rounds >= UNINSTALL_MISSING_ROUNDS;
    return watch->uninstalled;
}
