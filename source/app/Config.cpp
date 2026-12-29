// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/Config.h"

#include "json/Json.h"
#include "log/DebugLog.h"

namespace
{
// A sign-in kept before may hold a key of the backup folder's id as well, which is not read: the
// folder is found by its name.
const char kRefreshToken[] = "refresh_token";
} // namespace

bool LoadConfig(const UserSave &save, Config &config)
{
    std::string text;
    const Json saved = save.Read(configFile, text) ? Json::Parse(text) : Json();
    if (saved.IsEmpty())
    {
        debugPrintf("LoadConfig: no sign-in\n");
        return false;
    }
    config.refreshToken = saved[kRefreshToken].Str();
    return true;
}

void SaveConfig(UserSave &save, const Config &config)
{
    if (config.refreshToken.empty())
    {
        save.Remove(configFile);
        return;
    }
    Json saved;
    saved.Add(kRefreshToken, Json(config.refreshToken));
    save.Write(configFile, saved.Str(), SaveFileKind::Protected);
}
