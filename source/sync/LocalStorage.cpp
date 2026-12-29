// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/LocalStorage.h"

#include "log/DebugLog.h"

bool RemoveFiles(LocalStorage &storage, const std::vector<std::string> &paths)
{
    bool removed = true;
    for (const std::string &path : paths)
    {
        storage.Remove(path);
        if (FileExists(storage, path))
        {
            debugPrintf("RemoveFiles: %s cannot be deleted\n", path.c_str());
            removed = false;
        }
    }
    return removed;
}

void RemoveTree(LocalStorage &storage, const std::string &path)
{
    // A file lists no names, and a directory is not removed as a file: one call takes either.
    for (const std::string &name : storage.List(path))
    {
        RemoveTree(storage, path + "/" + name);
    }
    storage.Remove(path);
    storage.RemoveDirectory(path);
}
