// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/SaveArchives.h"

#include "app/DebugLog.h"
#include "sync/GameName.h"
#include "sync/ParamPfd.h"
#include "sync/ParamSfo.h"
#include "sync/Tar.h"
#include "save_folder_name.h"

#include <algorithm>
#include <ctime>
#include <utility>
#include <vector>

namespace
{
// What one read or write of a large file moves: small next to the console's memory, which a
// whole save could fill.
const unsigned long long kPieceBytes = 1024 * 1024;
// More than a PARAM.SFO or a PARAM.PFD ever holds; a larger one would fill the console's memory.
const unsigned long long kSigningFileLimit = 64 * 1024;
// What follows a save's name in the work directory: the new folder a download writes, and the save
// folder it replaces, which waits there until the new one is in place. A save folder's name has no
// dot, so neither is ever a save's own.
const char kWrittenSuffix[] = ".new";
const char kAsideSuffix[] = ".old";

/** Where a download writes a save folder before it is put in place. */
std::string WrittenFolder(const std::string &workDirectory, const std::string &name)
{
    return workDirectory + "/" + name + kWrittenSuffix;
}

/** Where a save folder waits while a download's new one takes its place. */
std::string AsideFolder(const std::string &workDirectory, const std::string &name)
{
    return workDirectory + "/" + name + kAsideSuffix;
}

/** Whether a save is the app's own, which only the system's save API writes. */
bool IsAppsSave(const std::string &name)
{
    const bool apps = save_folder_is_apps(name.data(), name.size()) != 0;
    if (apps)
    {
        debugPrintf("SaveArchives: %s is the app's own save, which no archive replaces\n",
                    name.c_str());
    }
    return apps;
}

/**
 * Whether a name ends in a suffix that follows something.
 * @param name the name; receives what comes before the suffix when it ends in it
 */
bool CutSuffix(std::string &name, const std::string &suffix)
{
    if (name.size() <= suffix.size() ||
        name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0)
    {
        return false;
    }
    name.erase(name.size() - suffix.size());
    return true;
}
} // namespace

void CleanUpSaveWrites(LocalStorage &storage, const std::string &savedata,
                       const std::string &workDirectory)
{
    for (const std::string &entry : storage.List(workDirectory))
    {
        const std::string path = workDirectory + "/" + entry;
        std::string name = entry;
        if (CutSuffix(name, kWrittenSuffix))
        {
            debugPrintf("CleanUpSaveWrites: %s was not put in place\n", name.c_str());
            RemoveTree(storage, path);
        }
        else if (CutSuffix(name, kAsideSuffix))
        {
            const std::string folder = savedata + "/" + name;
            // Only a save folder's own name goes into the savedata, never the app's own save.
            const bool restorable = save_folder_name_valid(name.data(), name.size()) &&
                                    !save_folder_is_apps(name.data(), name.size());
            const bool restored =
                restorable && !FileExists(storage, folder) && storage.Rename(path, folder);
            debugPrintf("CleanUpSaveWrites: %s %s\n", name.c_str(),
                        restored ? "is back in place" : "was replaced");
            if (!restored)
            {
                RemoveTree(storage, path);
            }
        }
    }
}

std::string CloudTime(std::time_t time)
{
    const std::tm *utc = time > 0 ? std::gmtime(&time) : nullptr;
    char text[32];
    if (utc == nullptr || std::strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%S.000Z", utc) == 0)
    {
        return std::string();
    }
    return text;
}

SaveArchives::SaveArchives(CloudStorage &cloud, SyncState &state, LocalStorage &storage,
                           SaveRegistry &registry, SyncDisplay &display,
                           const std::string &savedata, const std::string &workDirectory,
                           const SaveTarget *target)
    : m_cloud(cloud), m_state(state), m_storage(storage), m_registry(registry), m_display(display),
      m_scanner(storage, savedata), m_savedata(savedata), m_workDirectory(workDirectory),
      m_target(target), m_lost(false)
{
}

std::string SaveArchives::ArchivePath(const std::string &name) const
{
    return m_workDirectory + "/" + ArchiveTitle(name);
}

std::string SaveArchives::WriteArchive(const LocalSave &save, const std::string &path)
{
    // Written a file at a time, so a large save never sits in memory whole; the files come
    // sorted by name, as an archive has them.
    if (!m_storage.Write(path, std::string()))
    {
        debugPrintf("SaveArchives::WriteArchive: %s cannot be written\n", path.c_str());
        return std::string();
    }
    for (const std::string &name : save.files)
    {
        const std::string file = m_savedata + "/" + save.name + "/" + name;
        FileStatus status;
        if (!IsArchivableName(name) || !m_storage.Status(file, status) ||
            !m_storage.Append(path, TarHeader(name, status.size)) ||
            !CopyPart(path, file, 0, status.size) ||
            !m_storage.Append(path, std::string(TarPadding(status.size), '\0')))
        {
            debugPrintf("SaveArchives::WriteArchive: %s/%s cannot be archived\n", save.name.c_str(),
                        name.c_str());
            m_storage.Remove(path);
            return std::string();
        }
    }
    if (!m_storage.Append(path, TarEnd()))
    {
        debugPrintf("SaveArchives::WriteArchive: %s cannot be written\n", path.c_str());
        m_storage.Remove(path);
        return std::string();
    }
    return m_storage.Md5(path);
}

bool SaveArchives::CopyPart(const std::string &to, const std::string &from,
                            unsigned long long offset, unsigned long long size)
{
    std::string piece;
    for (unsigned long long done = 0; done < size; done += piece.size())
    {
        const std::size_t bytes = static_cast<std::size_t>(std::min(kPieceBytes, size - done));
        if (!m_storage.ReadPart(from, offset + done, bytes, piece) || !m_storage.Append(to, piece))
        {
            return false;
        }
    }
    return true;
}

bool SaveArchives::ListArchive(const std::string &path, std::vector<ArchivedFile> &files,
                               std::vector<TarFile> &signing) const
{
    FileStatus archive;
    if (!m_storage.Status(path, archive))
    {
        return false;
    }
    std::string block;
    unsigned long long offset = 0;
    while (m_storage.ReadPart(path, offset, kTarBlock, block))
    {
        ArchivedFile file{std::string(), 0, 0};
        const TarBlock read = ReadTarHeader(block, file.name, file.size);
        if (read != TarBlock::File)
        {
            return read == TarBlock::End;
        }
        file.offset = offset + kTarBlock;
        if (file.size > archive.size - file.offset)
        {
            return false;
        }
        if (file.name == paramSfoName || file.name == paramPfdName)
        {
            TarFile small{file.name, std::string()};
            if (file.size > kSigningFileLimit)
            {
                return false;
            }
            if (!m_storage.ReadPart(path, file.offset, static_cast<std::size_t>(file.size),
                                    small.content))
            {
                return false;
            }
            signing.push_back(std::move(small));
        }
        offset = file.offset + file.size + TarPadding(file.size);
        files.push_back(std::move(file));
    }
    // Without the end blocks the archive was cut short.
    return false;
}

std::string SaveArchives::ArchiveMd5(const LocalSave &save)
{
    const std::string path = ArchivePath(save.name);
    const std::string md5 = WriteArchive(save, path);
    m_storage.Remove(path);
    return md5;
}

bool SaveArchives::Fetch(const std::string &name, const CloudSave &cloudSave,
                         FetchedArchive &fetched)
{
    fetched.path = ArchivePath(name);
    const bool whole = m_cloud.DownloadFile(cloudSave.fileId, fetched.path) &&
                       m_storage.Md5(fetched.path) == cloudSave.md5 &&
                       ListArchive(fetched.path, fetched.files, fetched.signing);
    if (!whole)
    {
        m_storage.Remove(fetched.path);
        debugPrintf("SaveArchives::Fetch: %s could not be downloaded whole\n", name.c_str());
    }
    return whole;
}

Downloaded SaveArchives::Download(const std::string &name, const CloudSave &cloudSave)
{
    m_display.SetText(ProgressBar::Current,
                      "Downloading " + GameName(TitleId(name), cloudSave.texts.title));
    FetchedArchive fetched;
    if (!Fetch(name, cloudSave, fetched))
    {
        return Downloaded::Failed;
    }
    const bool resignRefused =
        m_target != nullptr && ResignSave(fetched.signing, *m_target) == ResignResult::Refused;
    if (resignRefused)
    {
        debugPrintf("SaveArchives::Download: %s cannot be made this user's\n", name.c_str());
    }
    if (!WriteOwn(name, cloudSave, fetched))
    {
        return Downloaded::Failed;
    }
    return resignRefused ? Downloaded::DoneNotResigned : Downloaded::Done;
}

bool SaveArchives::WriteOwn(const std::string &name, const CloudSave &cloudSave,
                            FetchedArchive &fetched)
{
    if (IsAppsSave(name))
    {
        m_storage.Remove(fetched.path);
        return false;
    }
    const std::string written = WrittenFolder(m_workDirectory, name);
    const std::string folder = m_savedata + "/" + name;
    m_storage.MakeDirectory(written);
    const bool whole = WriteSaveFiles(written, fetched.path, fetched.files, fetched.signing);
    m_storage.Remove(fetched.path);
    if (!whole || !PutInPlace(written, folder, AsideFolder(m_workDirectory, name)))
    {
        RemoveTree(m_storage, written);
        return false;
    }
    m_state.Record(name,
                   SaveBase{cloudSave.fileId, cloudSave.md5, m_scanner.ScanSave(name).fingerprint});
    m_registry.Register(folder);
    debugPrintf("SaveArchives::WriteOwn: %s saved\n", name.c_str());
    return true;
}

bool SaveArchives::PutInPlace(const std::string &written, const std::string &folder,
                              const std::string &aside)
{
    const bool replacing = FileExists(m_storage, folder);
    if (replacing && !m_storage.Rename(folder, aside))
    {
        debugPrintf("SaveArchives::PutInPlace: %s cannot be moved aside\n", folder.c_str());
        return false;
    }
    if (!m_storage.Rename(written, folder))
    {
        debugPrintf("SaveArchives::PutInPlace: %s cannot be put in place\n", folder.c_str());
        if (replacing && !m_storage.Rename(aside, folder))
        {
            debugPrintf("SaveArchives::PutInPlace: SAVE OUT OF PLACE: %s cannot be put back from "
                        "%s; the run stops\n",
                        folder.c_str(), aside.c_str());
            m_lost = true;
        }
        return false;
    }
    RemoveTree(m_storage, aside);
    return true;
}

Copied SaveArchives::Copy(const std::string &name, const CloudSave &cloudSave,
                          const CopyPlace &place)
{
    if (IsAppsSave(name))
    {
        return Copied::NotAllowed;
    }
    // The plugin refuses such a copy before the app starts; a folder made since is refused here.
    FileStatus there;
    if (m_storage.Status(place.savedata + "/" + name, there))
    {
        debugPrintf("SaveArchives::Copy: %s is there already\n", name.c_str());
        return Copied::Exists;
    }
    const bool own = place.savedata == m_savedata;
    // Without the user's ids no save can be made the user's; known before the download, so none is
    // fetched for nothing.
    if (!place.removable && TargetOf(place, own) == nullptr)
    {
        debugPrintf("SaveArchives::Copy: %s refused, the user's ids are unknown\n", name.c_str());
        return Copied::NotAllowed;
    }
    FetchedArchive fetched;
    if (!Fetch(name, cloudSave, fetched))
    {
        return Copied::Failed;
    }
    const Copied taken = TakeCopy(name, fetched, place, own);
    if (taken != Copied::Done)
    {
        m_storage.Remove(fetched.path);
        debugPrintf("SaveArchives::Copy: %s refused\n", name.c_str());
        return taken;
    }
    if (own)
    {
        return WriteOwn(name, cloudSave, fetched) ? Copied::Done : Copied::Failed;
    }
    return WriteElsewhere(name, fetched, place);
}

Copied SaveArchives::TakeCopy(const std::string &name, FetchedArchive &fetched,
                              const CopyPlace &place, bool own) const
{
    const auto sfo = std::find_if(fetched.signing.begin(), fetched.signing.end(),
                                  [](const TarFile &file) { return file.name == paramSfoName; });
    if (!own && sfo != fetched.signing.end() && ReadSfoCopyProtected(sfo->content))
    {
        return Copied::NotAllowed;
    }
    if (!HasRoom(place, place.savedata + "/" + name, fetched.files))
    {
        return Copied::NoRoom;
    }
    // A USB device keeps saves as they are, as the system copies them there.
    if (place.removable)
    {
        return Copied::Done;
    }
    // Refused, the save would stay someone else's, which the game may refuse; only the sync, which
    // brings the user's saves back, takes it so.
    return ResignSave(fetched.signing, *TargetOf(place, own)) == ResignResult::Refused
               ? Copied::NotAllowed
               : Copied::Done;
}

const SaveTarget *SaveArchives::TargetOf(const CopyPlace &place, bool own) const
{
    return own ? m_target : place.target;
}

Copied SaveArchives::WriteElsewhere(const std::string &name, FetchedArchive &fetched,
                                    const CopyPlace &place)
{
    const std::string folder = place.savedata + "/" + name;
    m_storage.MakeDirectory(folder);
    const bool written = WriteSaveFiles(folder, fetched.path, fetched.files, fetched.signing);
    m_storage.Remove(fetched.path);
    if (!written)
    {
        // Told before the room the written files took is given back.
        const bool full = !HasRoom(place, folder, fetched.files);
        RemoveHalfCopy(folder, fetched.files);
        return full ? Copied::NoRoom : Copied::Failed;
    }
    place.registry->Register(folder);
    debugPrintf("SaveArchives::WriteElsewhere: %s copied\n", name.c_str());
    return Copied::Done;
}

void SaveArchives::RemoveHalfCopy(const std::string &folder, const std::vector<ArchivedFile> &files)
{
    for (const ArchivedFile &file : files)
    {
        m_storage.Remove(folder + "/" + file.name);
    }
    m_storage.RemoveDirectory(folder);
}

bool SaveArchives::HasRoom(const CopyPlace &place, const std::string &folder,
                           const std::vector<ArchivedFile> &files) const
{
    unsigned long long free = 0;
    if (!place.removable || !m_storage.FreeBytes(place.savedata, free))
    {
        return true;
    }
    unsigned long long needed = 0;
    for (const ArchivedFile &file : files)
    {
        // What a write that failed left of a file takes no more room.
        FileStatus written{0, 0};
        const unsigned long long there =
            m_storage.Status(folder + "/" + file.name, written) ? written.size : 0;
        needed += file.size > there ? file.size - there : 0;
    }
    return needed <= free;
}

bool SaveArchives::WriteSaveFiles(const std::string &folder, const std::string &path,
                                  const std::vector<ArchivedFile> &files,
                                  const std::vector<TarFile> &signing)
{
    for (const ArchivedFile &file : files)
    {
        const std::string target = folder + "/" + file.name;
        const auto held = std::find_if(signing.begin(), signing.end(), [&file](const TarFile &each)
                                       { return each.name == file.name; });
        const bool written = held != signing.end()
                                 ? m_storage.Write(target, held->content)
                                 : m_storage.Write(target, std::string()) &&
                                       CopyPart(target, path, file.offset, file.size);
        if (!written)
        {
            debugPrintf("SaveArchives::WriteSaveFiles: %s/%s cannot be written\n", folder.c_str(),
                        file.name.c_str());
            return false;
        }
    }
    return true;
}

SaveTexts SaveArchives::LocalTexts(const std::string &name) const
{
    std::string sfo;
    return ReadLocalSfo(name, sfo) ? ReadSfoTexts(sfo) : SaveTexts();
}

bool SaveArchives::LocalCopyProtected(const std::string &name) const
{
    std::string sfo;
    return ReadLocalSfo(name, sfo) && ReadSfoCopyProtected(sfo);
}

bool SaveArchives::ReadLocalSfo(const std::string &name, std::string &sfo) const
{
    return m_storage.Read(m_savedata + "/" + name + "/" + paramSfoName, sfo);
}

void SaveArchives::QueueUpload(const LocalSave &save, const std::string &folderId,
                               const std::string &fileId, bool cloudOnly,
                               const std::function<void(const Json &)> &stored)
{
    const std::string path = ArchivePath(save.name);
    m_cloud.QueueFile(
        path,
        [this, &save, folderId, fileId, cloudOnly, path](FileToStore &file)
        {
            if (WriteArchive(save, path).empty())
            {
                return false;
            }
            const SaveTexts texts = LocalTexts(save.name);
            // Every console can then show what the save is without downloading the archive,
            // and the cloud dates the save as the console does, not by its upload.
            file = FileToStore{
                ArchiveTitle(save.name), DescribeSave(texts), folderId, fileId, cloudOnly,
                CloudTime(save.modified)};
            m_display.SetText(ProgressBar::Current,
                              "Uploading " + GameName(TitleId(save.name), texts.title));
            return true;
        },
        [this, path, stored](const Json &item)
        {
            m_storage.Remove(path);
            stored(item);
        });
}

void SaveArchives::UploadQueue(const std::vector<std::string> &names)
{
    m_cloud.RunQueue([this] { return Stopped(); });
    for (const std::string &name : names)
    {
        m_storage.Remove(ArchivePath(name));
    }
}

bool SaveArchives::Stopped() const
{
    return m_display.Cancelled() || m_cloud.IsFull() || m_lost;
}

bool SaveArchives::Lost() const
{
    return m_lost;
}
