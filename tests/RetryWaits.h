// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>

/**
 * Whether the waits before a request's repeats double from the first retry wait, each with its
 * random part (AddJitter()).
 * @param waits the waits before each repeat, in microseconds
 * @param repeats how many repeats there must be
 * @param slack how much longer than its jittered wait a wait may be, such as for waiting in steps
 * @return true when there are as many waits as repeats, each as long as it should be
 */
bool RetryWaitsDouble(const std::vector<unsigned long long> &waits, int repeats,
                      unsigned long long slack = 0);
