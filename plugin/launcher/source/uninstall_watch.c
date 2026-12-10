// SPDX-License-Identifier: GPL-3.0-or-later
#include "uninstall_watch.h"

int uninstall_watch_step(uninstall_watch *watch, int app_present, int uninstall_requested)
{
    if (app_present)
    {
        watch->seen_app = 1;
        watch->missing_rounds = 0;
    }
    else if (watch->seen_app && watch->missing_rounds < UNINSTALL_MISSING_ROUNDS)
    {
        ++watch->missing_rounds;
    }
    watch->uninstalled = watch->uninstalled || uninstall_requested ||
                         watch->missing_rounds >= UNINSTALL_MISSING_ROUNDS;
    return watch->uninstalled;
}
