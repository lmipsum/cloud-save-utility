// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

/** The flash shown writable, as CFW and HEN show it at /dev_blind. */
class WritableFlash
{
  public:
    virtual ~WritableFlash() = default;
    /**
     * Shows the flash writable, mounting it when nothing shows it so already.
     * @return the root it is writable under, such as "/dev_blind"; empty when it cannot be written
     */
    virtual std::string Open() = 0;
    /** Leaves the flash as the system had it, once Open() gave a root. */
    virtual void Close() = 0;
};
