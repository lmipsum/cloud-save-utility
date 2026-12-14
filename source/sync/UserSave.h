// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/SaveStore.h"

#include <map>
#include <string>
#include <vector>

/**
 * The logged-in user's own save of the app's: the sign-in, the sync state and the user's lists.
 * Writes and deletes are staged, and Commit() hands them to the store in one call; reads see what
 * is staged. A file written as it is already, of the same kind, is no change. For the app thread
 * only.
 */
class UserSave
{
  public:
    explicit UserSave(SaveStore &store);
    UserSave(const UserSave &) = delete;
    UserSave &operator=(const UserSave &) = delete;

    /**
     * Reads the save; what was staged is dropped. A save whose content is not known
     * (SaveLoad::Unknown) holds no file and takes no commit until it is loaded again.
     * @return what came of it; the save holds no file unless it is loaded
     */
    SaveLoad Load();
    /** The names of the files the save holds, as staged. */
    std::vector<std::string> Names() const;
    /**
     * A file's content, as staged.
     * @param name the file's name
     * @param content receives the content
     * @return false when the save has no such file
     */
    bool Read(const std::string &name, std::string &content) const;
    /**
     * Stages a file's write, which replaces a file of the name.
     * @param name the file's name, as SaveFileWrite::name allows it
     * @param content the file's content
     * @param kind how the system is to keep the file
     */
    void Write(const std::string &name, const std::string &content, SaveFileKind kind);
    /** Stages a file's delete; a file the save has not is no change. */
    void Remove(const std::string &name);
    /**
     * Hands what is staged to the store; nothing staged is nothing to do.
     * @return false when the store could not write it, which stays staged, or when the save's
     *         content is not known, which takes no write
     */
    bool Commit();
    /** Drops what is staged: the save holds what the store has, as the last load or commit left. */
    void Discard();

  private:
    SaveStore &m_store;
    /** The files as the store has them. */
    std::map<std::string, SaveFile> m_stored;
    /** The files as staged. */
    std::map<std::string, SaveFile> m_files;
    std::vector<SaveFileWrite> m_writes;
    std::vector<std::string> m_removes;
    bool m_known = true;
};
