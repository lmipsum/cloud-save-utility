// SPDX-License-Identifier: GPL-3.0-or-later
// Stands in for PSL1GHT's <sys/systime.h> when the app's code is built for the tests on a PC: the
// time calls the app makes, on the tests' own clock (FakeClock.h), so that a test runs no real
// waits and sees every one.
#pragma once

#include <ppu-types.h>

/** Waits on the tests' clock: moves it on and notes the wait. */
s32 sysUsleep(u32 useconds);
/** The tests' clock, in seconds and nanoseconds. */
s32 sysGetCurrentTime(u64 *sec, u64 *nsec);
