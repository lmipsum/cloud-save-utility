// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/Uninstall.h"

#include "sync/SaveArchives.h"
#include "sync/SaveScanner.h"

#include "console_names.h"

#include <algorithm>

bool RemoveFilesExcept(LocalStorage &storage, const std::string &directory,
                       const std::vector<std::string> &kept)
{
    std::vector<std::string> paths;
    for (const std::string &name : storage.List(directory))
    {
        const std::string path = directory + "/" + name;
        if (std::find(kept.begin(), kept.end(), path) == kept.end())
        {
            paths.push_back(path);
        }
    }
    return RemoveFiles(storage, paths);
}

bool CleanUpUsbSaveWrites(LocalStorage &storage)
{
    bool removed = true;
    for (const std::string &name : storage.List("/"))
    {
        const std::string device = "/" + name;
        if (device.starts_with(CONSOLE_USB_DEVICE_PREFIX))
        {
            removed = CleanUpDeviceSaveWrites(storage, device + usbSavedataDirectory) && removed;
        }
    }
    return removed;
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
