// SPDX-License-Identifier: GPL-3.0-or-later
#include "console/FileSafety.h"

#include "log/DebugLog.h"

namespace
{
// Names of the app's own, so a backup another tool keeps, such as category_game.xml.bak, stays.
const char kBackupSuffix[] = ".csu.bak";
const char kNewSuffix[] = ".csu.new";
// A copy's time in its name: year to second, as names sort.
const char kCopyTimeFormat[] = "%Y%m%d-%H%M%S";
const std::size_t kCopyTimeBytes = 32;
// Copies of the same second get a number; more than this many is not a user's doing.
const int kMaxCopiesPerName = 100;

/** Writes a file and reads it back, so that what is there is what was meant. */
bool WriteChecked(LocalStorage &storage, const std::string &path, const std::string &content)
{
    std::string written;
    return storage.Write(path, content) && storage.Read(path, written) && written == content;
}
} // namespace

bool ReplaceSafely(LocalStorage &storage, const std::string &path, const std::string &content)
{
    const std::string fresh = path + kNewSuffix;
    const std::string backup = ReplacedFile(path);
    if (!WriteChecked(storage, fresh, content))
    {
        storage.Remove(fresh);
        debugPrintf("ReplaceSafely: the new %s cannot be written\n", path.c_str());
        return false;
    }
    storage.Remove(backup);
    if (!storage.Rename(path, backup))
    {
        storage.Remove(fresh);
        debugPrintf("ReplaceSafely: %s cannot be kept\n", path.c_str());
        return false;
    }
    if (!storage.Rename(fresh, path))
    {
        // The file must not stay missing: the old one goes back by name, or else by its content;
        // both names of the app's stay beside it for whoever has to put it back by hand.
        std::string old;
        const bool restored = storage.Rename(backup, path) ||
                              (storage.Read(backup, old) && WriteChecked(storage, path, old));
        debugPrintf("ReplaceSafely: the new file cannot take the place of %s; %s\n", path.c_str(),
                    restored ? "put back" : "NOT put back");
        return false;
    }
    return true;
}

std::string ReplacedFile(const std::string &path)
{
    return path + kBackupSuffix;
}

void RemoveReplaceLeftovers(LocalStorage &storage, const std::string &path)
{
    storage.Remove(ReplacedFile(path));
    storage.Remove(path + kNewSuffix);
}

std::string KeepCopy(LocalStorage &storage, const std::string &directory, const std::string &name,
                     const std::string &content, std::time_t when)
{
    storage.MakeDirectory(WithoutTrailingSlash(directory));
    char stamp[kCopyTimeBytes] = "";
    const std::tm *utc = std::gmtime(&when);
    if (utc == nullptr || std::strftime(stamp, sizeof stamp, kCopyTimeFormat, utc) == 0)
    {
        return std::string();
    }
    const std::string stem = directory + name + "." + stamp;
    for (int number = 1; number <= kMaxCopiesPerName; ++number)
    {
        const std::string copy = number == 1 ? stem : stem + "-" + std::to_string(number);
        if (FileExists(storage, copy))
        {
            continue;
        }
        if (!WriteChecked(storage, copy, content))
        {
            // A copy that is not the file would be worse than none when put back.
            storage.Remove(copy);
            debugPrintf("KeepCopy: %s cannot be written\n", copy.c_str());
            return std::string();
        }
        return copy;
    }
    return std::string();
}
