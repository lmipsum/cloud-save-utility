// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The logged-in user's part of a run: every action on the user's saves needs the same few values,
 * which travel together as one, and starts from the same records, the user's sync state and where
 * the saves it downloads register, which are made in one place so that every action makes them
 * alike.
 */
#pragma once

#include "app/AppServices.h"
#include "console/ConsoleStorage.h"
#include "launcher/SaveRegisterRequest.h"
#include "sync/CloudStorage.h"
#include "sync/Resign.h"
#include "sync/SaveBrowser.h"
#include "sync/SyncState.h"
#include "sync/UserSave.h"

#include <string>

/** Where the logged-in user's saves are, and whom the saves downloaded for the user belong to. */
struct UserRun
{
    /** The console's hard disk. */
    ConsoleStorage &storage;
    /** The user's save, loaded, where the sign-in, the sync state and the user's lists are kept. */
    UserSave &save;
    /** The logged-in user's 8 digits. */
    std::string user;
    /** The user's work directory. */
    std::string work;
    /** The logged-in user's savedata directory. */
    std::string savedata;
    /** Whom a save downloaded is made to belong to; null to leave saves as they are. */
    const SaveTarget *target;
};

/**
 * Where a run registers the saves it downloads: through the launcher plugin while it runs, as for
 * notifications. Without it nothing takes the request, which would only grow, so then nothing is
 * registered.
 */
class DownloadRegistry : public SaveRegistry
{
  public:
    /**
     * @param storage the console's hard disk
     * @param launcher whether the launcher plugin runs, read at each registration, as a run may
     *        find out it does not
     */
    DownloadRegistry(LocalStorage &storage, const LauncherStatus &launcher);

    void Register(const std::string &folder) override;

  private:
    SaveRegisterRequest m_request;
    const LauncherStatus &m_launcher;
};

/**
 * The user's sync state, loaded from the user's save, and where the saves an action downloads
 * register. What changes of the state is kept only once the action calls state.Stage() and the run
 * commits the user's save.
 */
struct UserSyncRecords
{
    /**
     * Loads the state; a save without one gives every save no base.
     * @param run the user's part of the run
     * @param launcher whether the launcher plugin runs
     */
    UserSyncRecords(const UserRun &run, const LauncherStatus &launcher);
    UserSyncRecords(const UserSyncRecords &) = delete;
    UserSyncRecords &operator=(const UserSyncRecords &) = delete;

    SyncState state;
    DownloadRegistry registry;
};

/**
 * The user's saves in the cloud, for an action on them, with the records the action starts from.
 */
struct UserCloudBrowser
{
    /**
     * Loads the user's records; the saves are not listed until browser.Refresh().
     * @param cloud where the backup is kept
     * @param run the user's part of the run
     * @param launcher whether the launcher plugin runs
     * @param folderId the cloud id of the Cloud Save Utility folder; empty when there is none
     */
    UserCloudBrowser(CloudStorage &cloud, const UserRun &run, const LauncherStatus &launcher,
                     const std::string &folderId);
    UserCloudBrowser(const UserCloudBrowser &) = delete;
    UserCloudBrowser &operator=(const UserCloudBrowser &) = delete;

    UserSyncRecords records;
    SaveBrowser browser;
};
