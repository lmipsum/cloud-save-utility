// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/SyncState.h"

#include "json/Json.h"

namespace
{
// The state's file in the user's save.
const char kStateFile[] = "STATE.DAT";
// The key of the base array in the state, and of each base's fields.
const char kSaves[] = "saves";
const char kName[] = "name";
const char kFileId[] = "id";
const char kMd5[] = "md5";
const char kFingerprint[] = "fingerprint";
} // namespace

SyncState::SyncState(UserSave &save) : m_save(save) {}

bool SyncState::Load()
{
    m_bases.clear();
    std::string text;
    const Json state = m_save.Read(kStateFile, text) ? Json::Parse(text) : Json();
    if (!state.Has(kSaves))
    {
        return false;
    }
    for (const Json &save : state[kSaves].AsArray())
    {
        m_bases[save[kName].Str()] =
            SaveBase{save[kFileId].Str(), save[kMd5].Str(), save[kFingerprint].Str()};
    }
    return true;
}

std::vector<std::string> SyncState::Names() const
{
    std::vector<std::string> names;
    for (const auto &base : m_bases)
    {
        names.push_back(base.first);
    }
    return names;
}

const SaveBase *SyncState::Find(const std::string &name) const
{
    const auto base = m_bases.find(name);
    return base == m_bases.end() ? nullptr : &base->second;
}

void SyncState::Record(const std::string &name, const SaveBase &base)
{
    m_bases[name] = base;
}

void SyncState::Forget(const std::string &name)
{
    m_bases.erase(name);
}

bool SyncState::Save() const
{
    Json::Array saves;
    for (const auto &base : m_bases)
    {
        Json save;
        save.Add(kName, Json(base.first));
        save.Add(kFileId, Json(base.second.fileId));
        save.Add(kMd5, Json(base.second.md5));
        save.Add(kFingerprint, Json(base.second.fingerprint));
        saves.push_back(save);
    }
    Json state;
    state.Add(kSaves, Json(saves));
    // No backup is kept: a broken save counts as signed out, and the next sync finds the bases
    // again by the MD5 of each save's archive.
    m_save.Write(kStateFile, state.Str(), SaveFileKind::Protected);
    return m_save.Commit();
}
