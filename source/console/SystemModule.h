// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

#include <sysmodule/sysmodule.h>

/**
 * A system module, loaded while the object lives. One the app had loaded already stays loaded
 * after, as it was.
 */
class SystemModule
{
  public:
    explicit SystemModule(std::uint16_t id)
        : m_id(id),
          m_loadedHere(sysModuleIsLoaded(static_cast<sysModuleId>(id)) != SYSMODULE_LOADED &&
                       sysModuleLoad(static_cast<sysModuleId>(id)) == 0)
    {
    }

    ~SystemModule()
    {
        if (m_loadedHere)
        {
            sysModuleUnload(static_cast<sysModuleId>(m_id));
        }
    }

    SystemModule(const SystemModule &) = delete;
    SystemModule &operator=(const SystemModule &) = delete;

    /** Whether the module is loaded, so that its calls may be made. */
    bool Loaded() const
    {
        return sysModuleIsLoaded(static_cast<sysModuleId>(m_id)) == SYSMODULE_LOADED;
    }

  private:
    const std::uint16_t m_id;
    const bool m_loadedHere;
};
