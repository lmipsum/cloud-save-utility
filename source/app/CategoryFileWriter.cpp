// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/CategoryFileWriter.h"

#include "app/DebugLog.h"
#include "app/FileSafety.h"

#include "csu_paths.h"

namespace
{
const char kSystemFlash[] = "/dev_flash";
const char kCategoryName[] = "category_game.xml";
// Where the Game column's file is kept as it was before each change, for the user to put back by
// hand: on the hard disk, as the flash has little room and is what a change could break, in the
// app's own folder, which goes with the app.
const char kCategoryCopies[] = CSU_APP_DIR "category_backup/";
// The room the flash must have beyond the new file, which is written while the old one is still
// there: the clusters the files take beyond their bytes.
const unsigned long long kFlashSlackBytes = 64 * 1024;

/** Reads the whole file, as its size on the disk says it is. */
bool ReadWhole(const LocalStorage &storage, const std::string &path, std::string &content)
{
    FileStatus status;
    return storage.Status(path, status) && storage.Read(path, content) &&
           status.size == content.size();
}

/**
 * Writes an edit of the Game column's file under the writable root, once every check passed.
 * @param root the root the flash is writable under
 * @param original the file as the system has it, which the edit was made of
 * @param content the edited file
 * @return false when the file is as it was
 */
bool WriteCategory(LocalStorage &storage, const std::string &root, const std::string &original,
                   const std::string &content, std::time_t now)
{
    const std::string path = root + categoryFileOnFlash;
    std::string current;
    if (!ReadWhole(storage, path, current) || current != original)
    {
        debugPrintf("EditCategoryFile: the writable flash shows another Game column's file\n");
        return false;
    }
    unsigned long long free = 0;
    if (!storage.FreeBytes(root, free) || free < content.size() + kFlashSlackBytes)
    {
        debugPrintf("EditCategoryFile: the flash has no room for the new file\n");
        return false;
    }
    const std::string copy = KeepCopy(storage, kCategoryCopies, kCategoryName, original, now);
    if (copy.empty())
    {
        debugPrintf("EditCategoryFile: no copy of the Game column's file could be kept\n");
        return false;
    }
    const bool written = ReplaceSafely(storage, path, content);
    if (written)
    {
        RemoveReplaceLeftovers(storage, path);
    }
    debugPrintf("EditCategoryFile: %s; the file as it was is %s\n",
                written ? "written" : "NOT written", copy.c_str());
    return written;
}
} // namespace

bool EditCategoryFile(LocalStorage &storage, WritableFlash &flash,
                      const std::function<CategoryEdit(const std::string &)> &edit, std::time_t now)
{
    std::string category;
    if (!ReadWhole(storage, std::string(kSystemFlash) + categoryFileOnFlash, category))
    {
        debugPrintf("EditCategoryFile: the Game column's file cannot be read whole\n");
        return false;
    }
    const CategoryEdit edited = edit(category);
    if (edited.change != CategoryChange::Changed)
    {
        if (edited.change == CategoryChange::Refused)
        {
            debugPrintf("EditCategoryFile: the Game column's file is not as the app knows it\n");
        }
        return edited.change == CategoryChange::Unchanged;
    }
    const std::string root = flash.Open();
    if (root.empty())
    {
        debugPrintf("EditCategoryFile: the flash cannot be written\n");
        return false;
    }
    const bool written = WriteCategory(storage, root, category, edited.content, now);
    flash.Close();
    return written;
}
