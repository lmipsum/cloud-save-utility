// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/Config.h"

#include "app/DebugLog.h"
#include "json/Json.h"

namespace
{
const char kRefreshToken[] = "refresh_token";
const char kRootId[] = "root_id";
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
    if (saved.Has(kRootId))
    {
        config.rootFolderId = saved[kRootId].Str();
    }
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
    saved.Add(kRootId, Json(config.rootFolderId));
    save.Write(configFile, saved.Str(), SaveFileKind::Protected);
}
