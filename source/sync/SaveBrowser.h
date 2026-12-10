// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/CloudSaves.h"
#include "sync/CloudStorage.h"
#include "sync/LocalStorage.h"
#include "sync/SaveArchives.h"
#include "sync/SaveRegistry.h"
#include "sync/SaveScanner.h"
#include "sync/SyncDisplay.h"
#include "sync/SyncState.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

/** A game that has saves in the cloud. */
struct CloudGame
{
    std::string titleId;
    /** The game's title as the user sees it; its ID when the title is not known. */
    std::string name;
    /** How the user sees the game named, with its ID. */
    std::string label;
    /** Its saves in the cloud, the one stored last first. */
    std::vector<std::string> saves;
};

/** How a save in the cloud is on the console. */
enum class SaveStatus
{
    /** The console does not have it. */
    Missing,
    /** The console has the cloud's copy. */
    Same,
    /** The console has it with other content. */
    Different
};

/** What deleting a save from the cloud came to. */
enum class RemoveResult
{
    /** Moved to the cloud's trash, or gone from the cloud already. */
    Removed,
    /** The console has it, so the next sync would only upload it again. */
    OnConsole,
    Failed
};

/** What copying one of the user's saves to the cloud came to. */
enum class Uploaded
{
    Done,
    /** The save's game forbids copying it. */
    NotAllowed,
    /** The console has no such save, its archive could not be written, or the cloud refused it. */
    Failed
};

/**
 * The user's saves in the cloud, game by game, for copying or deleting them one at a time, and the
 * user's own saves for copying them there. A save copied either way gets its base, as one the sync
 * moved would. For the app thread only.
 */
class SaveBrowser
{
  public:
    /**
     * @param cloud where the backup is kept
     * @param state the base of every save
     * @param storage the console's hard disk
     * @param registry where each save folder copied whole to the user is registered
     * @param rootFolderId the cloud id of the Cloud Save Utility folder
     * @param savedata the user's savedata directory
     * @param workDirectory where archives and downloaded save folders are kept while they move
     *        (SaveArchives)
     * @param target whom a save copied to the user is made to belong to; null when the user's ids
     *        cannot be read, which refuses such a copy
     */
    SaveBrowser(CloudStorage &cloud, SyncState &state, LocalStorage &storage,
                SaveRegistry &registry, const std::string &rootFolderId,
                const std::string &savedata, const std::string &workDirectory,
                const SaveTarget *target);
    SaveBrowser(const SaveBrowser &) = delete;
    SaveBrowser &operator=(const SaveBrowser &) = delete;

    /** Lists the saves in the cloud anew; false when they cannot be listed. */
    bool Refresh();
    /** Whether the cloud has a save of the name, as last listed. */
    bool Has(const std::string &name) const;
    /** The games with saves in the cloud, sorted by name from A to Z. */
    std::vector<CloudGame> Games() const;
    /**
     * A save's archive in the cloud.
     * @param name a save from Games()
     */
    const CloudSave &Save(const std::string &name) const;
    /**
     * How a save from Games() is on the console. Its archive is written to tell, unless the base
     * already says the console has the cloud's copy.
     */
    SaveStatus Status(const std::string &name);
    /**
     * Moves a save to the cloud's trash, only when the console does not have it; its base goes with
     * it. A save the cloud no longer has, as the XMB may still list one, is removed already. The
     * user has confirmed it on the XMB already, so it asks nothing.
     */
    RemoveResult Remove(const std::string &name);
    /** Copies a save from Games() into a place, as SaveArchives::Copy() does; it asks nothing. */
    Copied Copy(const std::string &name, const CopyPlace &place);
    /**
     * Copies one of the user's saves to the cloud, as the sync uploads one: it replaces the cloud's
     * archive of the name, and gets its base, so that the next sync finds the two the same. Not
     * one whose game forbids copying it. It asks nothing; Has() and Save() still tell the listing
     * of before until Refresh().
     */
    Uploaded Upload(const std::string &name);
    /**
     * Copies a save of another savedata folder, a USB device's, to the cloud, kept there only:
     * it is not this user's, so no sync takes it down by itself, and it gets no base; a base the
     * user's own save of the name had goes, as that save is not the cloud's any more. It replaces
     * the cloud's archive of the name, and is refused as Upload() refuses one. It asks nothing.
     * @param folder the savedata folder the save is in
     * @param name the save's folder name
     * @return as Upload()
     */
    Uploaded UploadFrom(const std::string &folder, const std::string &name);
    /** The title of the user's save's game, as its PARAM.SFO has it; empty when not known. */
    std::string LocalTitle(const std::string &name) const;
    /**
     * The title of a save's game in another savedata folder, as LocalTitle() tells it.
     * @param folder the savedata folder the save is in
     * @param name the save's folder name
     */
    std::string TitleIn(const std::string &folder, const std::string &name) const;

  private:
    /**
     * Upload()'s and UploadFrom()'s steps: scans the save, refuses one whose game forbids copying
     * it, and uploads its archive in place of the cloud's of the name.
     * @param scanner reads the save in its savedata folder
     * @param archives writes and uploads the save's archive, from the same folder
     * @param name the save's folder name
     * @param cloudOnly whether the archive is marked as kept in the cloud only
     * @param stored takes the scanned save and what the cloud says of its stored archive, once it
     *        is stored
     * @return as Upload()
     */
    Uploaded UploadWith(const SaveScanner &scanner, SaveArchives &archives, const std::string &name,
                        bool cloudOnly,
                        const std::function<void(const LocalSave &, const Json &)> &stored);

    SyncState &m_state;
    CloudStorage &m_cloud;
    LocalStorage &m_storage;
    const SaveScanner m_scanner;
    /** The archives' progress, which nothing shows: a copy shows its own bar for each save. */
    NoSyncDisplay m_noDisplay;
    SaveArchives m_archives;
    const std::string m_rootFolderId;
    const std::string m_workDirectory;
    std::map<std::string, CloudSave> m_saves;
};
