// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/SaveScanner.h"

#include "log/DebugLog.h"

#include "console_names.h"
#include "csu_paths.h"
#include "save_folder_name.h"

#include <algorithm>
#include <sstream>

std::string UsbSavedataDirectory(const std::string &device)
{
    return CONSOLE_USB_DEVICE_PREFIX + device + usbSavedataDirectory;
}

std::string SavedataDirectory(const std::string &user)
{
    return CSU_USER_HOME_DIR + user + "/savedata";
}

SaveScanner::SaveScanner(const LocalStorage &storage, const std::string &savedata)
    : m_storage(storage), m_savedata(savedata)
{
}

std::vector<std::string> SaveScanner::Names() const
{
    std::vector<std::string> names = m_storage.List(m_savedata);
    // The app's own save, the user's sign-in and lists, is no save of the user's to back up.
    names.erase(std::remove_if(names.begin(), names.end(), [](const std::string &name)
                               { return save_folder_is_app_save(name.data(), name.size()); }),
                names.end());
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<LocalSave> SaveScanner::Scan() const
{
    std::vector<LocalSave> saves;
    for (const std::string &name : Names())
    {
        saves.push_back(ScanSave(name));
    }
    debugPrintf("SaveScanner::Scan: %u save folders\n", static_cast<unsigned int>(saves.size()));
    return saves;
}

LocalSave SaveScanner::ScanSave(const std::string &name) const
{
    LocalSave save;
    save.name = name;
    const std::string folder = m_savedata + "/" + name;
    std::vector<DirectoryEntry> entries = m_storage.ListWithStatus(folder);
    std::sort(entries.begin(), entries.end(),
              [](const DirectoryEntry &a, const DirectoryEntry &b) { return a.name < b.name; });
    std::ostringstream fingerprint;
    for (const DirectoryEntry &entry : entries)
    {
        save.files.push_back(entry.name);
        fingerprint << entry.name << ' ' << entry.status.size << ' ' << entry.status.modified
                    << '\n';
        save.modified = std::max(save.modified, entry.status.modified);
        save.bytes += entry.status.size;
    }
    save.fingerprint = fingerprint.str();
    return save;
}
