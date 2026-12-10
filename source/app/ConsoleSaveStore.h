// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/UserSave.h"

/**
 * The logged-in user's save of the app's (CSU_USER_SAVE_FOLDER), through the system's save API,
 * which alone writes it: not copyable, titled as the app, with the app's icon. The system lists it
 * in the Saved Data Utility, where the user deletes it with the sign-in.
 */
class ConsoleSaveStore : public SaveStore
{
  public:
    SaveLoad Load(std::map<std::string, SaveFile> &files) override;
    bool Store(const std::vector<SaveFileWrite> &writes,
               const std::vector<std::string> &removes) override;

  private:
    /**
     * Whether the last load found the save broken (SaveLoad::Broken), so that the next store
     * makes it anew.
     */
    bool m_broken = false;
};
