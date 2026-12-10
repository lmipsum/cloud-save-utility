// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "TestConsole.h"

#include "sync/LocalStorage.h"
#include "sync/SaveStore.h"

#include <string>

/**
 * A user's save as the files of a folder of a test console, as the system's save API keeps one
 * (ConsoleSaveStore): a save is there once its folder is, and each store writes it whole. A test
 * may have a load fail as the system's would.
 */
class FolderSaveStore : public SaveStore
{
  public:
    FolderSaveStore(LocalStorage &storage, const std::string &folder)
        : m_storage(storage), m_folder(folder)
    {
    }

    SaveLoad Load(std::map<std::string, SaveFile> &files) override
    {
        if (loadFails != SaveLoad::Loaded)
        {
            return loadFails;
        }
        FileStatus status;
        if (!m_storage.Status(m_folder, status))
        {
            return SaveLoad::Missing;
        }
        for (const std::string &name : m_storage.List(m_folder))
        {
            const auto kind = kinds.find(name);
            SaveFile &file = files[name];
            file.kind = kind != kinds.end() ? kind->second : SaveFileKind::Plain;
            m_storage.Read(m_folder + "/" + name, file.content);
        }
        return SaveLoad::Loaded;
    }

    bool Store(const std::vector<SaveFileWrite> &writes,
               const std::vector<std::string> &removes) override
    {
        ++stores;
        if (failing)
        {
            return false;
        }
        m_storage.MakeDirectory(m_folder);
        for (const SaveFileWrite &write : writes)
        {
            m_storage.Write(m_folder + "/" + write.name, write.content);
            kinds[write.name] = write.kind;
        }
        for (const std::string &name : removes)
        {
            m_storage.Remove(m_folder + "/" + name);
        }
        return true;
    }

    /** How many times the save was written. */
    int stores = 0;
    /** Whether a write of the save fails, as on a full disk. */
    bool failing = false;
    /** What a load comes to instead of reading the folder; Loaded to read it. */
    SaveLoad loadFails = SaveLoad::Loaded;
    /** How each file was last written. */
    std::map<std::string, SaveFileKind> kinds;

  private:
    LocalStorage &m_storage;
    std::string m_folder;
};

/** Where a console's user keeps the user's save in the tests. */
inline std::string SaveFolder(const TestConsole &on)
{
    return on.Scratch() + "/save";
}
