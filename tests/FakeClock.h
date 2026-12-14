// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <sys/systime.h>

#include <vector>

/** The clock the tests' sysGetCurrentTime() reads, which only sysUsleep() and the tests move. */
struct FakeClock
{
    /** The time now, in microseconds. */
    unsigned long long now = 0;
    /** Every sysUsleep() wait, in turn, in microseconds. */
    std::vector<unsigned long long> sleeps;

    /** Starts anew: at time 0, no waits. */
    void Reset();
};

/** The clock of the tests' time calls. */
extern FakeClock fakeClock;
