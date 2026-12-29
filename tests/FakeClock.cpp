// SPDX-License-Identifier: GPL-3.0-or-later
#include "FakeClock.h"

namespace
{
const unsigned long long kMicrosecondsPerSecond = 1000000;
const unsigned long long kNanosecondsPerMicrosecond = 1000;
} // namespace

FakeClock fakeClock;

void FakeClock::Reset()
{
    *this = FakeClock();
}

s32 sysUsleep(u32 useconds)
{
    fakeClock.sleeps.push_back(useconds);
    fakeClock.now += useconds;
    return 0;
}

s32 sysGetCurrentTime(u64 *sec, u64 *nsec)
{
    *sec = fakeClock.now / kMicrosecondsPerSecond;
    *nsec = fakeClock.now % kMicrosecondsPerSecond * kNanosecondsPerMicrosecond;
    return 0;
}
