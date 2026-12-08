// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/Uninstall.h"

#include <algorithm>

bool RemoveXmbLists(LocalStorage &storage, const XmbPlace &place)
{
    std::vector<std::string> paths;
    for (const std::string &name : AppXmbFiles(storage.List(place.directory)))
    {
        paths.push_back(place.directory + name);
    }
    // The scripts' folder is the app's own: whatever is in it is a row's script.
    for (const std::string &name : storage.List(place.scriptDirectory))
    {
        paths.push_back(place.scriptDirectory + name);
    }
    paths.push_back(place.actionFile);
    const bool removed = RemoveFiles(storage, paths);
    storage.RemoveDirectory(WithoutTrailingSlash(place.scriptDirectory));
    return removed;
}

bool RemoveFilesNamed(LocalStorage &storage, const std::string &directory,
                      const std::string &prefix, const std::vector<std::string> &kept)
{
    std::vector<std::string> paths;
    for (const std::string &name : storage.List(directory))
    {
        const std::string path = directory + "/" + name;
        if (name.compare(0, prefix.size(), prefix) == 0 &&
            std::find(kept.begin(), kept.end(), path) == kept.end())
        {
            paths.push_back(path);
        }
    }
    return RemoveFiles(storage, paths);
}

namespace
{
/** Whether any of the files is still there. */
bool AnyLeft(const LocalStorage &storage, const std::vector<std::string> &paths)
{
    FileStatus status;
    return std::any_of(paths.begin(), paths.end(),
                       [&](const std::string &path) { return storage.Status(path, status); });
}
} // namespace

LauncherTeardown AwaitLauncherTeardown(LocalStorage &storage, bool running,
                                       const std::vector<std::string> &states,
                                       unsigned int pollMicroseconds,
                                       unsigned int timeoutMicroseconds,
                                       const std::function<void(unsigned int)> &sleep)
{
    if (!running)
    {
        return LauncherTeardown::NoLauncher;
    }
    for (unsigned int waited = 0; AnyLeft(storage, states); waited += pollMicroseconds)
    {
        if (waited >= timeoutMicroseconds)
        {
            RemoveFiles(storage, states);
            return LauncherTeardown::TimedOut;
        }
        sleep(pollMicroseconds);
    }
    return LauncherTeardown::TornDown;
}
