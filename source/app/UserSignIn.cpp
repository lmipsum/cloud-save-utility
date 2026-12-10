// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/UserSignIn.h"

#include "app/XmbWrite.h"

bool KeepSignIn(UserSave &save, Config &config, const std::string &refreshToken)
{
    Config signedIn = config;
    signedIn.refreshToken = refreshToken;
    SaveConfig(save, signedIn);
    if (!save.Commit())
    {
        save.Discard();
        return false;
    }
    config = signedIn;
    return true;
}

bool ForgetSignIn(UserSave &save, Config &config)
{
    SaveConfig(save, Config());
    if (!RemoveUserXmbLists(save))
    {
        save.Discard();
        return false;
    }
    config = Config();
    return true;
}
