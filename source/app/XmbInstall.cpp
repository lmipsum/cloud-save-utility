// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/XmbInstall.h"

#include "app/CategoryFileWriter.h"
#include "app/DebugLog.h"

#include <cstdint>
#include <ctime>

#include <ppu-lv2.h>

namespace
{
// Where CFW and HEN show the flash writable, in the order webMAN MOD's installer tries them.
const char *const kWritableFlashes[] = {"/dev_blind", "/dev_habib", "/dev_rewrite"};
// sys_fs_mount and sys_fs_unmount, which make the flash writable at /dev_blind and undo it.
const u64 kSysFsMount = 837;
const u64 kSysFsUnmount = 838;
// An action a row's script wrote this long ago did not start the app, so it is not done any more.
const std::time_t kActionLifetimeSeconds = 600;

/** A text's address, as a system call takes it. */
u64 Address(const char *text)
{
    return static_cast<u64>(reinterpret_cast<std::uintptr_t>(text));
}

/** Creates each folder of a path that ends in a slash, as the game data lacks them before the
 * first lists. */
void MakeDirectories(LocalStorage &storage, const std::string &path)
{
    for (std::size_t slash = path.find('/', 1); slash != std::string::npos;
         slash = path.find('/', slash + 1))
    {
        storage.MakeDirectory(path.substr(0, slash));
    }
}

/**
 * The flash as CFW and HEN show it writable, or as this app mounts it so at /dev_blind, which it
 * then unmounts again: the flash stays as the system had it.
 */
class ConsoleFlash : public WritableFlash
{
  public:
    explicit ConsoleFlash(const LocalStorage &storage) : m_storage(storage) {}

    std::string Open() override
    {
        for (const char *flash : kWritableFlashes)
        {
            if (FileExists(m_storage, std::string(flash) + categoryFileOnFlash))
            {
                return flash;
            }
        }
        lv2syscall8(kSysFsMount, Address("CELL_FS_IOS:BUILTIN_FLSH1"), Address("CELL_FS_FAT"),
                    Address(kWritableFlashes[0]), 0, 0, 0, 0, 0);
        m_mounted = FileExists(m_storage, std::string(kWritableFlashes[0]) + categoryFileOnFlash);
        return m_mounted ? kWritableFlashes[0] : std::string();
    }

    void Close() override
    {
        if (m_mounted)
        {
            lv2syscall3(kSysFsUnmount, Address(kWritableFlashes[0]), 0, 0);
            m_mounted = false;
        }
    }

  private:
    const LocalStorage &m_storage;
    bool m_mounted = false;
};
} // namespace

bool InstallXmbFolder(LocalStorage &storage, const XmbPlace &place)
{
    ConsoleFlash flash(storage);
    const std::string entry = XmbCategoryEntry(place);
    const auto insert = [&entry](const std::string &category)
    { return InsertXmbCategoryEntry(category, entry); };
    return EditCategoryFile(storage, flash, insert, std::time(nullptr));
}

bool UninstallXmbFolder(LocalStorage &storage)
{
    ConsoleFlash flash(storage);
    return EditCategoryFile(storage, flash, RemoveXmbCategoryEntries, std::time(nullptr));
}

bool WriteXmbLists(LocalStorage &storage, const XmbPlace &place, const XmbLists &lists)
{
    MakeDirectories(storage, place.directory);
    MakeDirectories(storage, place.scriptDirectory);
    // The lists go first: should a script then fail, a row starts nothing rather than the action
    // of a row of the last lists that had its key.
    bool written = true;
    for (const XmbFile &file : lists.files)
    {
        written = written && storage.Write(place.directory + file.name, file.content);
    }
    // The views of the last lists that these do not have, such as of a game gone from the cloud
    // or of a sort no longer offered, go with them.
    for (const std::string &old : StaleXmbFiles(storage.List(place.directory), lists))
    {
        storage.Remove(place.directory + old);
    }
    // The rows of the last lists, such as of a save gone from the cloud, start nothing any more.
    for (const std::string &old : storage.List(place.scriptDirectory))
    {
        storage.Remove(place.scriptDirectory + old);
    }
    for (const XmbScript &script : lists.scripts)
    {
        written = written && storage.Write(place.scriptDirectory + script.key + xmbScriptSuffix,
                                           XmbScriptText(place, script));
    }
    if (!written)
    {
        debugPrintf("WriteXmbLists: the lists cannot be written\n");
    }
    return written;
}

std::string TakeXmbAction(LocalStorage &storage, const XmbPlace &place)
{
    FileStatus status;
    std::string action;
    if (!storage.Status(place.actionFile, status) || !storage.Read(place.actionFile, action))
    {
        return std::string();
    }
    storage.Remove(place.actionFile);
    if (std::time(nullptr) - status.modified > kActionLifetimeSeconds)
    {
        debugPrintf("TakeXmbAction: an old action is left undone\n");
        return std::string();
    }
    // The script's "log" ends the action with a line end, which is no part of it.
    while (!action.empty() && (action.back() == '\n' || action.back() == '\r'))
    {
        action.pop_back();
    }
    return action;
}
