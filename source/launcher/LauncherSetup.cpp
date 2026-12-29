// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher/LauncherSetup.h"

#include "console/FileSafety.h"
#include "log/DebugLog.h"
#include "text/Hex.h"

#include <cstdint>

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

/**
 * Adds the plugin's line to the boot list, unless it has it; a list there is copied first.
 * @param storage the console's hard disk
 * @param place where the plugin and the boot list are
 * @param now the time, which names the copy
 * @param changed set to true when the line was added; untouched otherwise
 * @return false when the list could not be read, copied or written, or a replace cut short left
 *         it only beside its place
 */
bool AddBootLine(LocalStorage &storage, const LauncherPlace &place, std::time_t now, bool &changed)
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
    const std::string updated = WithBootLine(list, place.bundled);
    if (updated == list)
    {
        return true;
    }
    const std::string name = place.bootList.substr(place.bootList.rfind('/') + 1);
    if (listed && KeepCopy(storage, place.backupDirectory, name, list, now).empty())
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

/** Whether the launcher that runs noted the file as the one it was loaded from. */
bool LoadedFrom(const LocalStorage &storage, const LauncherPlace &place, const FileStatus &file)
{
    std::string loaded;
    return storage.Read(place.loadedFile, loaded) && loaded == LauncherStamp(file);
}
} // namespace

std::string LauncherStamp(const FileStatus &status)
{
    return HexWord(static_cast<std::uint32_t>(status.size)) + ' ' +
           HexWord(static_cast<std::uint32_t>(status.modified));
}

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
    // A boot list a replace cut short left only under the app's name holds the user's own lines,
    // which must be put back first.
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
        const std::string kept = WithoutBootLine(list, place.bundled);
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
    return true;
}

bool LauncherInPlace(const LocalStorage &storage, const LauncherPlace &place)
{
    std::string list;
    return FileExists(storage, place.bundled) && storage.Read(place.bootList, list) &&
           HasLine(list, place.bundled);
}

LauncherSetup SetUpLauncher(LocalStorage &storage, const LauncherPlace &place, std::time_t now)
{
    FileStatus bundled = {0, 0};
    if (!storage.Status(place.bundled, bundled))
    {
        debugPrintf("SetUpLauncher: the app brings no launcher\n");
        return LauncherSetup::Failed;
    }
    bool changed = false;
    if (!AddBootLine(storage, place, now, changed))
    {
        return LauncherSetup::Failed;
    }
    // The launcher that runs stays the one the console started with, which an update does not
    // touch: a plugin file it was not loaded from runs only from the next start.
    changed = changed || !LoadedFrom(storage, place, bundled);
    if (changed)
    {
        debugPrintf("SetUpLauncher: the launcher runs from the next start\n");
    }
    return changed ? LauncherSetup::Changed : LauncherSetup::Unchanged;
}
