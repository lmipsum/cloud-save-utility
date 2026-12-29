// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/Clock.h"

#include <ctime>

/** The console's own clock. */
class SystemClock : public Clock
{
  public:
    std::time_t Seconds() const override
    {
        return std::time(nullptr);
    }
};
