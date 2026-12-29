// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/SaveBrowser.h"

#include "log/DebugLog.h"
#include "sync/GameName.h"
#include "sync/ParamSfo.h"
#include "sync/SaveRegistry.h"

#include <algorithm>
#include <utility>

SaveBrowser::SaveBrowser(CloudStorage &cloud, SyncState &state, LocalStorage &storage,
                         SaveRegistry &registry, const std::string &rootFolderId,
                         const std::string &savedata, const std::string &workDirectory,
                         const SaveTarget *target)
    : m_state(state), m_cloud(cloud), m_storage(storage), m_scanner(storage, savedata),
      m_archives(cloud, state, storage, registry, m_noDisplay, savedata, workDirectory, target),
      m_rootFolderId(rootFolderId), m_workDirectory(workDirectory)
{
}

bool SaveBrowser::Refresh()
{
    return ListCloudSaves(m_cloud, m_rootFolderId, m_state, m_saves);
}

bool SaveBrowser::Has(const std::string &name) const
{
    return m_saves.contains(name);
}

std::vector<CloudGame> SaveBrowser::Games() const
{
    std::vector<CloudGame> games;
    std::string title;
    // The saves are sorted by name, so the saves of a game come one after the other.
    for (const auto &save : m_saves)
    {
        const std::string titleId = TitleId(save.first);
        if (games.empty() || games.back().titleId != titleId)
        {
            title.clear();
            games.push_back(CloudGame{.titleId = titleId});
        }
        if (title.empty())
        {
            title = save.second.texts.title.empty() ? m_archives.LocalTexts(save.first).title
                                                    : save.second.texts.title;
            games.back().name = GameName(titleId, title);
            games.back().label = GameLabel(titleId, title);
        }
        games.back().saves.push_back(save.first);
    }
    // RFC 3339 times in one form sort as text does.
    for (CloudGame &game : games)
    {
        std::stable_sort(game.saves.begin(), game.saves.end(),
                         [this](const std::string &a, const std::string &b)
                         { return Save(a).modified > Save(b).modified; });
    }
    std::stable_sort(games.begin(), games.end(),
                     [](const CloudGame &a, const CloudGame &b)
                     {
                         return LessIgnoringCase(a.name, b.name) ||
                                (!LessIgnoringCase(b.name, a.name) && a.titleId < b.titleId);
                     });
    return games;
}

const CloudSave &SaveBrowser::Save(const std::string &name) const
{
    return m_saves.at(name);
}

SaveStatus SaveBrowser::Status(const std::string &name)
{
    const CloudSave &cloud = Save(name);
    const LocalSave local = m_scanner.ScanSave(name);
    if (!local.IsSave())
    {
        return SaveStatus::Missing;
    }
    const SaveBase *base = m_state.Find(name);
    const bool baseSaysSame = base != nullptr && base->fileId == cloud.fileId &&
                              base->md5 == cloud.md5 && base->fingerprint == local.fingerprint;
    if (baseSaysSame || m_archives.ArchiveMd5(local) == cloud.md5)
    {
        return SaveStatus::Same;
    }
    return SaveStatus::Different;
}

Copied SaveBrowser::Copy(const std::string &name, const CopyPlace &place, ExistingSave existing)
{
    debugPrintf("SaveBrowser::Copy: %s\n", name.c_str());
    return m_archives.Copy(name, Save(name), place, existing);
}

bool SaveBrowser::Replaces(const CopyPlace &place) const
{
    return m_archives.Replaces(place);
}

UploadQueued SaveBrowser::QueueUpload(const std::string &name,
                                      const std::function<void(bool)> &done)
{
    return QueueWith(
        m_scanner, m_archives, name, false,
        [this](const LocalSave &save, const Json &item)
        {
            m_state.Record(save.name,
                           SaveBase{item["id"].Str(), item["md5Checksum"].Str(), save.fingerprint});
        },
        done);
}

UploadQueued SaveBrowser::QueueUploadFrom(const std::string &folder, const std::string &name,
                                          const std::function<void(bool)> &done)
{
    // Another folder would replace the archives the queued saves' callbacks still hold.
    if (m_otherQueued && folder != m_otherFolder)
    {
        debugPrintf("SaveBrowser::QueueUploadFrom: %s refused, as saves of %s are queued\n",
                    folder.c_str(), m_otherFolder.c_str());
        return UploadQueued::OtherFolder;
    }
    SaveArchives &archives = ArchivesOf(folder);
    // The user's own save of the name keeps its base no longer: with it the next sync would take
    // the cloud's new archive for the user's and download it over theirs.
    const UploadQueued queued = QueueWith(
        *m_otherScanner, archives, name, true,
        [this](const LocalSave &save, const Json &) { m_state.Forget(save.name); }, done);
    m_otherQueued = m_otherQueued || queued == UploadQueued::Queued;
    return queued;
}

SaveArchives &SaveBrowser::ArchivesOf(const std::string &folder)
{
    if (m_otherArchives == nullptr || m_otherFolder != folder)
    {
        m_otherFolder = folder;
        m_otherScanner.reset(new SaveScanner(m_storage, folder));
        m_otherArchives.reset(new SaveArchives(m_cloud, m_state, m_storage, m_noRegistry,
                                               m_noDisplay, folder, m_workDirectory, nullptr));
    }
    return *m_otherArchives;
}

UploadQueued
SaveBrowser::QueueWith(const SaveScanner &scanner, SaveArchives &archives, const std::string &name,
                       bool cloudOnly,
                       const std::function<void(const LocalSave &, const Json &)> &stored,
                       const std::function<void(bool)> &done)
{
    LocalSave save = scanner.ScanSave(name);
    if (!save.IsSave())
    {
        return UploadQueued::Missing;
    }
    if (archives.LocalCopyProtected(name))
    {
        return UploadQueued::NotAllowed;
    }
    debugPrintf("SaveBrowser::QueueWith: %s%s\n", name.c_str(), cloudOnly ? ", cloud only" : "");
    m_queuedSaves.push_back(std::move(save));
    const LocalSave &queued = m_queuedSaves.back();
    archives.QueueUpload(queued, m_rootFolderId, Has(name) ? Save(name).fileId : std::string(),
                         cloudOnly,
                         [&queued, stored, done](const Json &item)
                         {
                             const bool kept = item.Has("id");
                             if (kept)
                             {
                                 stored(queued, item);
                             }
                             done(kept);
                         });
    return UploadQueued::Queued;
}

void SaveBrowser::RunQueue(const CloudStorage::Stop &stop)
{
    std::vector<std::string> names;
    for (const LocalSave &save : m_queuedSaves)
    {
        names.push_back(save.name);
    }
    m_archives.UploadQueue(names, stop);
    m_queuedSaves.clear();
    m_otherQueued = false;
}

std::string SaveBrowser::LocalTitle(const std::string &name) const
{
    return m_archives.LocalTexts(name).title;
}

std::string SaveBrowser::TitleIn(const std::string &folder, const std::string &name) const
{
    std::string sfo;
    return m_storage.Read(folder + "/" + name + "/" + paramSfoName, sfo) ? ReadSfoTitle(sfo)
                                                                         : std::string();
}

RemoveQueued SaveBrowser::QueueRemove(const std::string &name,
                                      const std::function<void(bool)> &done)
{
    if (m_scanner.ScanSave(name).IsSave())
    {
        return RemoveQueued::OnConsole;
    }
    if (!Has(name))
    {
        m_state.Forget(name);
        return RemoveQueued::Removed;
    }
    m_cloud.QueueTrash(Save(name).fileId,
                       [this, name, done](bool trashed)
                       {
                           if (trashed)
                           {
                               debugPrintf("SaveBrowser::QueueRemove: %s\n", name.c_str());
                               m_state.Forget(name);
                               m_saves.erase(name);
                           }
                           done(trashed);
                       });
    return RemoveQueued::Queued;
}
