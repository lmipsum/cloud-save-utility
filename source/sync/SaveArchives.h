// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/CloudSaves.h"
#include "sync/CloudStorage.h"
#include "sync/LocalStorage.h"
#include "sync/Resign.h"
#include "sync/SaveRegistry.h"
#include "sync/SaveScanner.h"
#include "sync/SyncDisplay.h"
#include "sync/SyncState.h"

#include <ctime>
#include <functional>
#include <string>
#include <vector>

/**
 * A time as Drive writes modifiedDate.
 * @param time seconds since 1970, UTC
 * @return the time, such as "2026-11-14T10:56:21.000Z"; empty when it is not known
 */
std::string CloudTime(std::time_t time);

/**
 * Finishes what a run that ended while putting a downloaded or copied save in place left in a work
 * directory (SaveArchives::WriteOwn(), SaveArchives::Copy()): a new save folder not yet in place
 * goes; a save folder moved aside goes back in place when the savedata has no folder of its name,
 * and stays aside while it cannot, as it is the save's only copy there; else it goes: a save is
 * moved aside only to be replaced by its copy in the cloud, which the sync or the user chose and
 * which stays there, so the one aside is never the only copy wanted. When the game wrote the save
 * again after the run ended, the sync state that run kept nothing of finds both sides changed and
 * asks. A name no save folder can have, or the app's own save's, never goes into the savedata.
 * @param storage the console's disks
 * @param savedata the user's savedata directory, or a USB device's
 * @param workDirectory the user's work directory, which SaveArchives was given, or the USB
 *        device's (UsbSaveWritesDirectory())
 */
void CleanUpSaveWrites(LocalStorage &storage, const std::string &savedata,
                       const std::string &workDirectory);

/**
 * Finishes what a copy to a USB device left in the device's work folder, as CleanUpSaveWrites()
 * does, then removes the folder once it is empty, so that the device keeps nothing of the app's.
 * @param storage the console's disks
 * @param savedata the device's savedata folder (UsbSavedataDirectory())
 * @return whether the work folder is gone; false too when savedata is no USB device's, which is
 *         left as it is
 */
bool CleanUpDeviceSaveWrites(LocalStorage &storage, const std::string &savedata);

/** What downloading a save came to. */
enum class Downloaded
{
    Failed,
    Done,
    /** Downloaded as it was, as it could not be made the target's; the game may refuse it. */
    DoneNotResigned
};

/** Where a copy of saves from the cloud goes, and whose they become there. */
struct CopyPlace
{
    /**
     * The directory the save folders go in. The user's own savedata makes a copy a download, as
     * the sync's, with its base.
     */
    std::string savedata;
    /**
     * Whom a copied save is made to belong to. A USB device takes none: it keeps saves as they
     * are. A user's place without one, as when that user's ids cannot be read, refuses every
     * save. The user's own savedata takes the SaveArchives' target instead, alike.
     */
    const SaveTarget *target;
    /**
     * Where each save folder copied whole is registered. The user's own savedata takes the
     * SaveArchives' registry instead.
     */
    SaveRegistry *registry;
    /**
     * Whether it is a USB device: its save folders are written whole in its work folder
     * (UsbSaveWritesDirectory()) before they take their place, and its lack of room is told apart
     * from other failures.
     */
    bool removable;
};

/** What a copy does with a save folder of its name at its place. */
enum class ExistingSave
{
    /** Leaves it, and the copy is refused. */
    Keep,
    /** Replaces it, where the place takes that (SaveArchives::Replaces()): the user chose so. */
    Replace
};

/** What copying a save came to. */
enum class Copied
{
    Done,
    /** The place has a save folder of the name already, which the copy was not to replace. */
    Exists,
    /**
     * The save's game forbids copying it to another user or a USB device, or it cannot be made
     * the user's it goes to.
     */
    NotAllowed,
    /** The USB device has too little room for the save. */
    NoRoom,
    Failed
};

/**
 * A user's saves as archives: writing a save's archive, and downloading an archive from the
 * cloud into its save folder, made the user's own on the way. For the app thread only.
 */
class SaveArchives
{
  public:
    /**
     * @param cloud where the archives are kept
     * @param state the base of every save
     * @param storage the console's hard disk
     * @param registry where each save folder a download wrote whole is registered
     * @param display what the user sees of a download
     * @param savedata the user's savedata directory
     * @param workDirectory where archives are kept while they move, and save folders while they
     *        are written; on the savedata's disk, as a save folder moves from there into place
     * @param target whom a save downloaded is made to belong to; null to leave downloads as they
     *        are, and to refuse copies to the user
     */
    SaveArchives(CloudStorage &cloud, SyncState &state, LocalStorage &storage,
                 SaveRegistry &registry, SyncDisplay &display, const std::string &savedata,
                 const std::string &workDirectory, const SaveTarget *target);
    SaveArchives(const SaveArchives &) = delete;
    SaveArchives &operator=(const SaveArchives &) = delete;

    /** Where a save's archive is kept while it moves. */
    std::string ArchivePath(const std::string &name) const;
    /**
     * The MD5 a save's archive has now, worked out as the archive is made, which is written
     * nowhere.
     * @return the MD5; empty when a file of the save cannot be read or archived
     */
    std::string ArchiveMd5(const LocalSave &save) const;
    /**
     * Downloads a save from the cloud. The archive's MD5 and every header are checked, and the save
     * is written whole in the work directory, before its folder takes the place of the save's: a
     * disk failure or a run that ends halfway leaves the save as it was (CleanUpSaveWrites()).
     * A save of another user or console is made the target's; one that cannot be is still
     * downloaded, as it is. A save downloaded whole has its folder registered, so that the system
     * lists it.
     * @param name the save
     * @param cloudSave its archive in the cloud
     * @return what came of it
     */
    Downloaded Download(const std::string &name, const CloudSave &cloudSave);
    /**
     * Copies a save from the cloud into a place, as the Saved Data Utility copies one: over a save
     * folder of the same name only where the place takes that (Replaces()) and the copy is to
     * replace it, and one whose game forbids copying never to another user or a USB device. A save
     * copied to a user is made that user's, and refused when it cannot be, rather than left one the
     * game may refuse; the app's own save is never copied. A copy into the user's own savedata is
     * written as Download() writes one, with its base; one to a USB device is written whole in the
     * device's work folder before it takes its place, so that a save it replaces stays whole
     * until then, and the device needs room for both; one to another user is written in place and
     * keeps no base. What a failed copy wrote is removed again, so that the next copy is not
     * refused for it. On a USB device, a save an earlier copy left aside goes back first, and the
     * work folder is gone once the copy ends, whatever it came to (CleanUpDeviceSaveWrites()); a
     * device whose work folder cannot be told is refused (Failed). A save copied whole has its
     * folder registered.
     * @param name the save
     * @param cloudSave its archive in the cloud
     * @param place where it goes
     * @param existing what the copy does with a save folder of its name there
     * @return what came of it
     */
    Copied Copy(const std::string &name, const CloudSave &cloudSave, const CopyPlace &place,
                ExistingSave existing);
    /**
     * Whether a copy to a place may replace a save folder of its name there, as the Saved Data
     * Utility's copy replaces one in the logged-in user's savedata and on a USB device; never in
     * another user's.
     * @param place where the copy goes
     * @return whether it may
     */
    bool Replaces(const CopyPlace &place) const;
    /** The texts of a save's PARAM.SFO on the console; empty when it cannot be read. */
    SaveTexts LocalTexts(const std::string &name) const;
    /** Whether a save's PARAM.SFO on the console forbids copying it (ReadSfoCopyProtected()). */
    bool LocalCopyProtected(const std::string &name) const;
    /**
     * Queues a save's archive for upload. The archive is made when its turn comes: in memory when
     * it fits in one request (oneRequestBytes), else written to ArchivePath(), which goes once it
     * is uploaded.
     * @param save the save; it must outlive the queue's run
     * @param folderId the cloud folder of the archives
     * @param fileId the archive to replace in the cloud; empty to create one
     * @param cloudOnly whether to mark it as kept in the cloud only
     * @param stored takes what the cloud says about the stored archive; without "id" when it
     *        failed
     */
    void QueueUpload(const LocalSave &save, const std::string &folderId, const std::string &fileId,
                     bool cloudOnly, const std::function<void(const Json &)> &stored);
    /**
     * Uploads the cloud's whole queue, until all is uploaded, the user stops or the cloud is full;
     * the archives a stopped queue leaves behind are removed.
     * @param names the saves whose archives were queued, by this or by another SaveArchives with
     *        the same work directory
     * @param stop asked between requests besides Stopped(); true drops the rest; may be empty
     */
    void UploadQueue(const std::vector<std::string> &names,
                     const CloudStorage::Stop &stop = CloudStorage::Stop());
    /**
     * True when the user stopped, the cloud has no room left or a save is out of place (Lost()).
     */
    bool Stopped() const;
    /**
     * True when a save folder moved aside could not be put back after its new one failed to take
     * its place: the savedata lacks the save, which waits in the work directory until the next
     * run's CleanUpSaveWrites(), so nothing more of this run may act on the saves.
     */
    bool Lost() const;

  private:
    /** Where a file's content lies in an archive. */
    struct ArchivedFile
    {
        std::string name;
        unsigned long long offset;
        unsigned long long size;
    };

    /** A save's archive downloaded whole, ready to be written into a save folder. */
    struct FetchedArchive
    {
        std::string path;
        std::vector<ArchivedFile> files;
        /** Only these are held in memory: a resign changes them, and they are small. */
        std::vector<TarFile> signing;
    };

    /** Takes an archive's bytes as they are made; false when it cannot. */
    typedef std::function<bool(const std::string &bytes)> ArchiveSink;

    /**
     * The sizes of a save's files, and of its archive.
     * @param save the save
     * @param sizes receives each file's size, in the order of save.files
     * @param archive receives the archive's size
     * @return false when a file cannot be archived, or its size cannot be read
     */
    bool ArchiveSizes(const LocalSave &save, std::vector<unsigned long long> &sizes,
                      unsigned long long &archive) const;
    /**
     * Makes a save's archive, a header, a piece of a file or a padding at a time, so that a large
     * save never sits in memory whole.
     * @param save the save
     * @param sizes its files' sizes (ArchiveSizes())
     * @param sink takes the archive's bytes in turn
     * @return false when a file cannot be read whole, or sink refused bytes
     */
    bool MakeArchive(const LocalSave &save, const std::vector<unsigned long long> &sizes,
                     const ArchiveSink &sink) const;
    /**
     * Writes a save's archive to a file; a file that could not be written whole is removed.
     * @param save the save
     * @param sizes its files' sizes (ArchiveSizes())
     * @param path where the archive goes
     * @return false when it could not be written whole
     */
    bool WriteArchive(const LocalSave &save, const std::vector<unsigned long long> &sizes,
                      const std::string &path);
    /** Reads a save's PARAM.SFO on the console; false when it cannot be read. */
    bool ReadLocalSfo(const std::string &name, std::string &sfo) const;
    /**
     * Downloads a save's archive and reads its headers, checking its MD5 first.
     * @param name the save
     * @param cloudSave its archive in the cloud
     * @param fetched receives the archive; nothing is left of it when it fails
     * @return false when it could not be downloaded whole
     */
    bool Fetch(const std::string &name, const CloudSave &cloudSave, FetchedArchive &fetched);
    /**
     * Writes a fetched archive into the user's own save folder, with its base, as Download()
     * describes: into a new folder in the work directory, which then takes the place of the save
     * folder; the archive is removed.
     * @param name the save, never the app's own: its callers refuse that before the fetch
     * @param cloudSave its archive in the cloud, which the base records
     * @param fetched the archive (Fetch())
     * @return false when a file cannot be written or the folder cannot be put in place; the save
     *         folder is then as it was
     */
    bool WriteOwn(const std::string &name, const CloudSave &cloudSave, FetchedArchive &fetched);
    /**
     * Puts a save folder written whole in place of the save's, which waits aside until then.
     * @param written the new folder
     * @param folder the save folder, which may be there or not
     * @param aside where the save folder waits until the new one is in place
     * @return false when the new folder is not in place; the save folder is then as it was, or
     *         aside when it cannot be put back (Lost())
     */
    bool PutInPlace(const std::string &written, const std::string &folder,
                    const std::string &aside);
    /**
     * Removes what a copy that failed wrote: half a save is no save, and its folder would refuse
     * the next copy.
     * @param folder the copy's new save folder
     * @param files the archive's files, which it may have written
     */
    void RemoveHalfCopy(const std::string &folder, const std::vector<ArchivedFile> &files);
    /**
     * Whether a place takes a fetched save, as Copy() describes, which is then made the place's
     * user's; a user's place has TargetOf() already.
     * @param own whether the place is the user's own savedata
     * @return Done when it takes it; else why it does not
     */
    Copied TakeCopy(const std::string &name, FetchedArchive &fetched, const CopyPlace &place,
                    bool own) const;
    /**
     * Whom a save copied to a place is made to belong to.
     * @param own whether the place is the user's own savedata, which takes the archives' target
     * @return null when the user's ids cannot be read, or for a USB device
     */
    const SaveTarget *TargetOf(const CopyPlace &place, bool own) const;
    /**
     * Copies a save as Copy() describes, a USB device's work folder known to be there to take it.
     * @param name the save
     * @param cloudSave its archive in the cloud
     * @param place where it goes
     * @param existing what the copy does with a save folder of its name there
     * @return what came of it
     */
    Copied CopyInto(const std::string &name, const CloudSave &cloudSave, const CopyPlace &place,
                    ExistingSave existing);
    /**
     * The folder a copy to a place writes a save's files in: a USB device's in its work folder,
     * another user's in place.
     * @param place where the copy goes
     * @param name the save
     * @return the folder
     */
    std::string CopyFolder(const CopyPlace &place, const std::string &name) const;
    /**
     * Writes a fetched archive that TakeCopy() took into a new save folder of another user, as
     * Copy() describes; the archive is removed.
     * @return Done, else Failed
     */
    Copied WriteElsewhere(const std::string &name, FetchedArchive &fetched, const CopyPlace &place);
    /**
     * Writes a fetched archive that TakeCopy() took into a new folder in a USB device's work
     * folder, which then takes the place of the save folder, as Copy() describes. The archive is
     * removed, and the save folder put in place is registered.
     * @param name the save
     * @param fetched the archive, fetched and taken
     * @param place the USB device
     * @return Done; NoRoom when the device ran out of room, else Failed, the save folder then as
     *         it was, or aside when it cannot be put back. That marks the run stopped (Lost()) and
     *         logs SAVE OUT OF PLACE, even when Copy()'s clean-up after the copy puts the save
     *         back.
     */
    Copied WriteToDevice(const std::string &name, FetchedArchive &fetched, const CopyPlace &place);
    /**
     * Whether a USB device has room for what a save's files still need in the folder the copy
     * writes them in (CopyFolder()): all of them before the copy, beside a save folder it
     * replaces, the rest after a write failed. A disk that cannot tell has room.
     */
    bool HasRoom(const CopyPlace &place, const std::string &folder,
                 const std::vector<ArchivedFile> &files) const;

    /**
     * Copies part of a file to the end of another, a piece at a time.
     * @param to the file to add to; Write() created it
     * @param from the file to copy from
     * @param offset where the part starts in from
     * @param size the part's bytes
     * @return false when from cannot be read whole, or to cannot be written
     */
    bool CopyPart(const std::string &to, const std::string &from, unsigned long long offset,
                  unsigned long long size);
    /**
     * Reads an archive's headers, and the content of the files a resign changes.
     * @param path the archive
     * @param files receives where each file lies in it
     * @param signing receives PARAM.SFO and PARAM.PFD, which are small
     * @return false when it is not a save's archive, is cut short, or holds a PARAM.SFO or
     *         PARAM.PFD too large to be one
     */
    bool ListArchive(const std::string &path, std::vector<ArchivedFile> &files,
                     std::vector<TarFile> &signing) const;
    /**
     * Writes a save's files from its archive into the save folder.
     * @param folder the save folder
     * @param path the archive
     * @param files where each file lies in the archive
     * @param signing the files a resign changed, written as they are now
     * @return false when a file cannot be written
     */
    bool WriteSaveFiles(const std::string &folder, const std::string &path,
                        const std::vector<ArchivedFile> &files,
                        const std::vector<TarFile> &signing);

    CloudStorage &m_cloud;
    SyncState &m_state;
    LocalStorage &m_storage;
    SaveRegistry &m_registry;
    SyncDisplay &m_display;
    const SaveScanner m_scanner;
    const std::string m_savedata;
    const std::string m_workDirectory;
    const SaveTarget *m_target;
    bool m_lost;
};
