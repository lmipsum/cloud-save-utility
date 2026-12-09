// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/LauncherSetup.h"

#include "app/DebugLog.h"
#include "app/FileSafety.h"

namespace
{
// webMAN MOD's installer ends its lines so; Cobra reads either end.
const char kLineEnd[] = "\r\n";

/** Where the line that starts at a place of a boot list ends: at its '\n', or at the list's end. */
std::size_t EndOfLine(const std::string &list, std::size_t start)
{
    const std::size_t end = list.find('\n', start);
    return end == std::string::npos ? list.size() : end;
}

/**
 * Whether a line of a boot list names the path, as Cobra reads it: its line end and the spaces
 * before it are no part of the name.
 * @param start where the line starts
 * @param end where its text ends (EndOfLine())
 */
bool NamesPath(const std::string &list, std::size_t start, std::size_t end, const std::string &path)
{
    while (end > start && (list[end - 1] == '\r' || list[end - 1] == ' '))
    {
        --end;
    }
    return end - start == path.size() && list.compare(start, end - start, path) == 0;
}

/** Whether a boot list names the path on a line of its own. */
bool HasLine(const std::string &list, const std::string &path)
{
    for (std::size_t start = 0; start <= list.size(); start = EndOfLine(list, start) + 1)
    {
        if (NamesPath(list, start, EndOfLine(list, start), path))
        {
            return true;
        }
    }
    return false;
}

/** The folder a file is in; empty when its path has none. */
std::string FolderOf(const std::string &path)
{
    const std::size_t folder = path.rfind('/');
    return folder == std::string::npos ? std::string() : path.substr(0, folder);
}

/** Copies the bundled plugin over the installed one, unless they are the same file already. */
bool CopyPlugin(LocalStorage &storage, const LauncherPlace &place, bool &changed)
{
    const std::string bundled = storage.Md5(place.bundled);
    if (bundled.empty())
    {
        debugPrintf("SetUpLauncher: the app brings no launcher\n");
        return false;
    }
    if (storage.Md5(place.installed) == bundled)
    {
        return true;
    }
    std::string plugin;
    const std::string folder = FolderOf(place.installed);
    if (!folder.empty())
    {
        storage.MakeDirectory(folder);
    }
    if (!storage.Read(place.bundled, plugin) || !storage.Write(place.installed, plugin))
    {
        debugPrintf("SetUpLauncher: the launcher cannot be copied\n");
        return false;
    }
    changed = true;
    return true;
}

/** Adds the plugin's line to the boot list, unless it has it. */
bool AddBootLine(LocalStorage &storage, const LauncherPlace &place, bool &changed)
{
    const bool listed = FileExists(storage, place.bootList);
    // A replace cut short left the user's lines only under the app's name: a new list would leave
    // them there, where the uninstall's clean-up would delete them.
    if (!listed && FileExists(storage, ReplacedFile(place.bootList)))
    {
        debugPrintf("SetUpLauncher: the boot list is missing, kept beside it\n");
        return false;
    }
    std::string list;
    if (listed && !storage.Read(place.bootList, list))
    {
        debugPrintf("SetUpLauncher: the boot list cannot be read\n");
        return false;
    }
    const std::string updated = WithBootLine(list, place.installed);
    if (updated == list)
    {
        return true;
    }
    FileStatus backup = {0, 0};
    if (listed && !storage.Status(place.bootListBackup, backup) &&
        !storage.Write(place.bootListBackup, list))
    {
        debugPrintf("SetUpLauncher: the boot list cannot be kept\n");
        return false;
    }
    // The user's lines are never written over in place: a write cut short would lose them.
    const bool written = listed ? ReplaceSafely(storage, place.bootList, updated)
                                : storage.Write(place.bootList, updated);
    if (!written)
    {
        debugPrintf("SetUpLauncher: the boot list cannot be written\n");
        return false;
    }
    RemoveReplaceLeftovers(storage, place.bootList);
    changed = true;
    return true;
}
} // namespace

std::string WithBootLine(const std::string &list, const std::string &path)
{
    if (HasLine(list, path))
    {
        return list;
    }
    const bool ended = list.empty() || list.back() == '\n';
    return list + (ended ? "" : kLineEnd) + path + kLineEnd;
}

std::string WithoutBootLine(const std::string &list, const std::string &path)
{
    std::string kept;
    for (std::size_t start = 0; start < list.size(); start = EndOfLine(list, start) + 1)
    {
        const std::size_t end = EndOfLine(list, start);
        if (!NamesPath(list, start, end, path))
        {
            // The line with its own line end, as the list has it.
            kept.append(list, start, (end < list.size() ? end + 1 : end) - start);
        }
    }
    return kept;
}

bool RemoveLauncher(LocalStorage &storage, const LauncherPlace &place)
{
    // A boot list a replace cut short left only under the app's name: the user's own lines are
    // there, which must be put back before the plugin's file may go.
    if (!FileExists(storage, place.bootList) && FileExists(storage, ReplacedFile(place.bootList)))
    {
        debugPrintf("RemoveLauncher: the boot list is missing, kept beside it\n");
        return false;
    }
    if (FileExists(storage, place.bootList))
    {
        std::string list;
        if (!storage.Read(place.bootList, list))
        {
            debugPrintf("RemoveLauncher: the boot list cannot be read\n");
            return false;
        }
        const std::string kept = WithoutBootLine(list, place.installed);
        // Cobra loads nothing without a list, as with an empty one.
        if (kept.empty())
        {
            storage.Remove(place.bootList);
            if (FileExists(storage, place.bootList))
            {
                debugPrintf("RemoveLauncher: the empty boot list cannot be deleted\n");
                return false;
            }
        }
        else if (kept != list && !ReplaceSafely(storage, place.bootList, kept))
        {
            debugPrintf("RemoveLauncher: the boot list cannot be written\n");
            return false;
        }
        RemoveReplaceLeftovers(storage, place.bootList);
    }
    // Only once Cobra no longer names it; the plugin that runs now is in memory, not in its file.
    storage.Remove(place.installed);
    if (FileExists(storage, place.installed))
    {
        debugPrintf("RemoveLauncher: the launcher cannot be deleted\n");
        return false;
    }
    // Only an empty folder goes: other plugins may be in it.
    const std::string folder = FolderOf(place.installed);
    if (!folder.empty())
    {
        storage.RemoveDirectory(folder);
    }
    return true;
}

bool LauncherInPlace(const LocalStorage &storage, const LauncherPlace &place)
{
    std::string list;
    return FileExists(storage, place.installed) && storage.Read(place.bootList, list) &&
           HasLine(list, place.installed);
}

LauncherSetup SetUpLauncher(LocalStorage &storage, const LauncherPlace &place)
{
    bool changed = false;
    if (!CopyPlugin(storage, place, changed) || !AddBootLine(storage, place, changed))
    {
        return LauncherSetup::Failed;
    }
    if (changed)
    {
        debugPrintf("SetUpLauncher: the launcher runs from the next start\n");
    }
    return changed ? LauncherSetup::Changed : LauncherSetup::Unchanged;
}
