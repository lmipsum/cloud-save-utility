// SPDX-License-Identifier: GPL-3.0-or-later
#include "console/Profile.h"

#include "console/CellImports.h"
#include "console/SystemModule.h"
#include "log/DebugLog.h"

#include <cstdio>
#include <cstring>

namespace
{
// A user's folder name: the user's id in eight digits; the room fits any id.
const char kUserFolderFormat[] = "%08u";
const std::size_t kUserFolderBytes = 11;
} // namespace

std::optional<std::string> FindLoggedInUser()
{
    const SystemModule module(cellSysmoduleUserInfo);
    if (!module.Loaded())
    {
        debugPrintf("FindLoggedInUser: the system's user module cannot be loaded\n");
        return std::nullopt;
    }
    CellUserInfoUserStat stat;
    std::memset(&stat, 0, sizeof stat);
    const int read = cellUserInfoGetStat(cellUserIdCurrent, &stat);
    if (read != 0)
    {
        debugPrintf("FindLoggedInUser: the system answered %08x\n",
                    static_cast<unsigned int>(read));
        return std::nullopt;
    }
    char user[kUserFolderBytes];
    // The console's C++ library offers snprintf only outside std.
    snprintf(user, sizeof user, kUserFolderFormat, stat.id);
    debugPrintf("FindLoggedInUser: user %s\n", user);
    return std::string(user);
}

std::string MakeUserDirectory(LocalStorage &storage, const std::string &parent,
                              const std::string &user)
{
    const std::string directory = parent + user;
    storage.MakeDirectory(WithoutTrailingSlash(parent));
    storage.MakeDirectory(directory);
    return directory;
}
