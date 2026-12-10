// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/UserSave.h"

#include "log/DebugLog.h"

#include <algorithm>

UserSave::UserSave(SaveStore &store) : m_store(store) {}

SaveLoad UserSave::Load()
{
    m_stored.clear();
    const SaveLoad loaded = m_store.Load(m_stored);
    if (loaded != SaveLoad::Loaded)
    {
        m_stored.clear();
    }
    m_known = loaded != SaveLoad::Unknown;
    Discard();
    return loaded;
}

std::vector<std::string> UserSave::Names() const
{
    std::vector<std::string> names;
    for (const auto &file : m_files)
    {
        names.push_back(file.first);
    }
    return names;
}

bool UserSave::Read(const std::string &name, std::string &content) const
{
    const auto file = m_files.find(name);
    if (file == m_files.end())
    {
        return false;
    }
    content = file->second.content;
    return true;
}

void UserSave::Write(const std::string &name, const std::string &content, SaveFileKind kind)
{
    const auto known = m_files.find(name);
    if (known != m_files.end() && known->second.content == content && known->second.kind == kind)
    {
        return;
    }
    m_files[name] = SaveFile{content, kind};
    m_removes.erase(std::remove(m_removes.begin(), m_removes.end(), name), m_removes.end());
    const auto staged =
        std::find_if(m_writes.begin(), m_writes.end(),
                     [&name](const SaveFileWrite &write) { return write.name == name; });
    if (staged != m_writes.end())
    {
        staged->content = content;
        staged->kind = kind;
        return;
    }
    m_writes.push_back(SaveFileWrite{name, content, kind});
}

void UserSave::Remove(const std::string &name)
{
    if (m_files.erase(name) == 0)
    {
        return;
    }
    m_writes.erase(std::remove_if(m_writes.begin(), m_writes.end(),
                                  [&name](const SaveFileWrite &write)
                                  { return write.name == name; }),
                   m_writes.end());
    m_removes.push_back(name);
}

bool UserSave::Commit()
{
    if (m_writes.empty() && m_removes.empty())
    {
        return true;
    }
    if (!m_known)
    {
        debugPrintf("UserSave::Commit: the save could not be read, so it is not written\n");
        return false;
    }
    if (!m_store.Store(m_writes, m_removes))
    {
        debugPrintf("UserSave::Commit: the save cannot be written\n");
        return false;
    }
    m_stored = m_files;
    m_writes.clear();
    m_removes.clear();
    return true;
}

void UserSave::Discard()
{
    m_files = m_stored;
    m_writes.clear();
    m_removes.clear();
}
