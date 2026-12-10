// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <map>
#include <string>
#include <vector>

/** How the system keeps a file of the user's save. */
enum class SaveFileKind
{
    /** Kept encrypted, readable through the save API alone: the sign-in and the sync state. */
    Protected,
    /** Kept as it is, for the XMB and the plugins to read by its path: the user's lists. */
    Plain
};

/** A file of the user's save. */
struct SaveFile
{
    std::string content;
    SaveFileKind kind;
};

/** A file to write into the user's save. */
struct SaveFileWrite
{
    /** The file's name: 8.3, capitals, digits, '-' and '_'. */
    std::string name;
    std::string content;
    SaveFileKind kind;
};

/** What reading the user's save came to. */
enum class SaveLoad
{
    Loaded,
    /** The user has no save, as before the first sign-in. */
    Missing,
    /** The system found the save broken: the next write makes it anew. */
    Broken,
    /**
     * The save could not be read for another reason, so what it holds is not known: it may hold a
     * sign-in that a write would lose, so nothing is written to it.
     */
    Unknown
};

/**
 * Where the user's save is kept: the system's save API on the console (ConsoleSaveStore.h), which
 * alone writes into the save's folder.
 */
class SaveStore
{
  public:
    virtual ~SaveStore() = default;

    /**
     * Reads every file of the logged-in user's save.
     * @param files receives each file by its name; empty unless the save is loaded
     * @return what came of it
     */
    virtual SaveLoad Load(std::map<std::string, SaveFile> &files) = 0;
    /**
     * Writes files into the user's save and deletes others, in one go and in their order; a save
     * that is missing is made, and one that the last load found broken is made anew.
     * @return false when the save could not be written
     */
    virtual bool Store(const std::vector<SaveFileWrite> &writes,
                       const std::vector<std::string> &removes) = 0;
};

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
     * @return false when the save has no such file
     */
    bool Read(const std::string &name, std::string &content) const;
    /** Stages a file's write, which replaces a file of the name. */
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
