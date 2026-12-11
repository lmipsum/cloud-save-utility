// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/UserSave.h"

#include <map>
#include <string>
#include <vector>

/** The folder in the user's Drive that holds every backup. */
const std::string driveFolderName = "Cloud Save Utility";

/** What a save was like, on the console and in the cloud, when the two last held the same. */
struct SaveBase
{
    /** The cloud id of the save's archive. */
    std::string fileId;
    /** The archive's MD5. */
    std::string md5;
    /** LocalSave::fingerprint of the save folder then. */
    std::string fingerprint;
};

/**
 * The base of every save: what it was like when the console and the cloud last held the same.
 * A change since then, on either side, is what the sync acts on. The state is kept in the user's
 * save. A change is kept in memory until Stage() stages the whole state, once a sync or an action
 * ends, for the run's one commit of the save: a run that ends before leaves the state of before,
 * and the next sync finds out again what changed since. For the app thread only.
 */
class SyncState
{
  public:
    /** @param save the user's save, loaded, where the state is kept */
    explicit SyncState(UserSave &save);
    SyncState(const SyncState &) = delete;
    SyncState &operator=(const SyncState &) = delete;

    /**
     * Reads the state from the user's save.
     * @return false when the save holds no state; there are then no bases
     */
    bool Load();

    /** The names of the saves that have a base. */
    std::vector<std::string> Names() const;
    /**
     * The base of a save.
     * @param name the save folder's name
     * @return the base; null when the save has none
     */
    const SaveBase *Find(const std::string &name) const;
    /** Sets the base of a save in memory; Stage() keeps it. */
    void Record(const std::string &name, const SaveBase &base);
    /** Drops the base of a save in memory; Stage() keeps that. */
    void Forget(const std::string &name);
    /**
     * Stages the state in the user's save, which the run commits once, with the XMB's lists
     * (UserSave::Commit()): each commit takes the system seconds.
     */
    void Stage() const;

  private:
    UserSave &m_save;
    std::map<std::string, SaveBase> m_bases;
};
