// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb/XmbInstall.h"

#include "log/DebugLog.h"
#include "xmb/CategoryFileWriter.h"

#include <cstdint>
#include <ctime>

#include <ppu-lv2.h>

namespace
{
// Where CFW and HEN show the flash writable, in the order webMAN MOD's installer tries them
// (add_mygame() in
// https://github.com/aldostools/webMAN-MOD/blob/master/_Projects_/updater/source/main.c).
const char *const kWritableFlashes[] = {"/dev_blind", "/dev_habib", "/dev_rewrite"};
// sys_fs_mount and sys_fs_unmount, which make the flash writable at /dev_blind and undo it, as
// webMAN MOD calls them (SC_FS_MOUNT, SC_FS_UMOUNT in
// https://github.com/aldostools/webMAN-MOD/blob/master/include/file/file_devs.h).
const u64 kSysFsMount = 837;
const u64 kSysFsUnmount = 838;
// An action a row's script wrote this long ago did not start the app, so it is not done any more.
const std::time_t kActionLifetimeSeconds = 600;

/** A text's address, as a system call takes it. */
u64 Address(const char *text)
{
    return static_cast<u64>(reinterpret_cast<std::uintptr_t>(text));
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
