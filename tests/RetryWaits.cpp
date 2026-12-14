// SPDX-License-Identifier: GPL-3.0-or-later
#include "RetryWaits.h"

#include "auth/AuthorizedSend.h"

bool RetryWaitsDouble(const std::vector<unsigned long long> &waits, int repeats,
                      unsigned long long slack)
{
    if (waits.size() != static_cast<std::size_t>(repeats))
    {
        return false;
    }
    unsigned long long wait = kFirstRetryWaitMicroseconds;
    for (const unsigned long long waited : waits)
    {
        if (waited < wait || waited >= wait + kMaxRetryJitterMicroseconds + slack)
        {
            return false;
        }
        wait *= 2;
    }
    return true;
}
