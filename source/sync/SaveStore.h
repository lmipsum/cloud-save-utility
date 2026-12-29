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
     * @param writes the files to write, each replacing a file of its name
     * @param removes the names of the files to delete
     * @return false when the save could not be written
     */
    virtual bool Store(const std::vector<SaveFileWrite> &writes,
                       const std::vector<std::string> &removes) = 0;
};
