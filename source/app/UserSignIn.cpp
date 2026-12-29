// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/UserSignIn.h"

#include "xmb/XmbWrite.h"

void KeepSignIn(UserSave &save, Config &config, const std::string &refreshToken)
{
    config.refreshToken = refreshToken;
    SaveConfig(save, config);
}

bool ForgetSignIn(UserSave &save, Config &config)
{
    SaveConfig(save, Config());
    RemoveUserXmbLists(save);
    if (!save.Commit())
    {
        save.Discard();
        return false;
    }
    config = Config();
    return true;
}
