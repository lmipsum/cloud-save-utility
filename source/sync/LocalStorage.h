// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/DebugLog.h"

#include <cstddef>
#include <ctime>
#include <string>
#include <vector>

/** What the sync needs to know of a file to tell whether it changed. */
struct FileStatus
{
    unsigned long long size;
    std::time_t modified;
};

/** A name in a directory, with its file's status. */
struct DirectoryEntry
{
    std::string name;
    FileStatus status;
};

/**
 * The console's hard disk as the sync sees it, so that the sync does not depend on the console's
 * file system calls.
 */
class LocalStorage
{
  public:
    virtual ~LocalStorage() = default;

    /**
     * The names in a directory.
     * @param directory the directory
     * @return the names, without "." and ".."; empty when the directory cannot be read
     */
    virtual std::vector<std::string> List(const std::string &directory) const = 0;
    /**
     * A file's size and when it last changed.
     * @param path the file
     * @param status receives them
     * @return false when there is no such file
     */
    virtual bool Status(const std::string &path, FileStatus &status) const = 0;
    /**
     * The names in a directory with their files' statuses, which a console reads in one go rather
     * than file by file.
     * @param directory the directory
     * @return the entries, without "." and ".."; empty when the directory cannot be read
     */
    virtual std::vector<DirectoryEntry> ListWithStatus(const std::string &directory) const
    {
        std::vector<DirectoryEntry> entries;
        for (const std::string &name : List(directory))
        {
            DirectoryEntry entry{name, {0, 0}};
            Status(directory + "/" + name, entry.status);
            entries.push_back(entry);
        }
        return entries;
    }
    /**
     * A file's MD5, the way Drive reports md5Checksum.
     * @param path the file
     * @return the digest as lowercase hex; empty when the file cannot be read
     */
    virtual std::string Md5(const std::string &path) const = 0;
    /**
     * Reads a whole file.
     * @param path the file
     * @param content receives its content
     * @return false when it cannot be read
     */
    virtual bool Read(const std::string &path, std::string &content) const = 0;
    /**
     * Reads part of a file.
     * @param path the file
     * @param offset where the part starts
     * @param size the part's bytes
     * @param content receives the part
     * @return false when the file cannot be read, or ends before the part does
     */
    virtual bool ReadPart(const std::string &path, unsigned long long offset, std::size_t size,
                          std::string &content) const = 0;
    /**
     * Writes a whole file, replacing one that is there.
     * @param path the file
     * @param content its content
     * @return false when it cannot be written
     */
    virtual bool Write(const std::string &path, const std::string &content) = 0;
    /**
     * Adds to the end of a file; one that is not there is created.
     * @param path the file
     * @param content what to add
     * @return false when it cannot be written
     */
    virtual bool Append(const std::string &path, const std::string &content) = 0;
    /** Deletes a file; one that is not there is fine. */
    virtual void Remove(const std::string &path) = 0;
    /**
     * Moves a file or a directory to another path on the same disk, in its directory or another.
     * @param from the file or directory
     * @param to its new path; there must be nothing there
     * @return false when it stays where it was
     */
    virtual bool Rename(const std::string &from, const std::string &to) = 0;
    /** Creates a directory; one that exists already stays as it is. */
    virtual void MakeDirectory(const std::string &path) = 0;
    /** Deletes an empty directory; one that is not there, or not empty, stays as it is. */
    virtual void RemoveDirectory(const std::string &path) = 0;
    /**
     * The room left on the disk a directory is on.
     * @param directory the directory
     * @param bytes receives the free bytes
     * @return false when the disk cannot tell
     */
    virtual bool FreeBytes(const std::string &directory, unsigned long long &bytes) const = 0;
};

/**
 * Whether a file or directory is there.
 * @param storage the disk
 * @param path the file
 */
inline bool FileExists(const LocalStorage &storage, const std::string &path)
{
    FileStatus status;
    return storage.Status(path, status);
}

/**
 * Deletes files; one that is not there is fine.
 * @param storage the disk
 * @param paths the files
 * @return false when one of them is still there
 */
inline bool RemoveFiles(LocalStorage &storage, const std::vector<std::string> &paths)
{
    bool removed = true;
    for (const std::string &path : paths)
    {
        storage.Remove(path);
        if (FileExists(storage, path))
        {
            debugPrintf("RemoveFiles: %s cannot be deleted\n", path.c_str());
            removed = false;
        }
    }
    return removed;
}

/**
 * Deletes a file, or a directory with everything in it; one that is not there is fine.
 * @param storage the disk
 * @param path the file or directory
 */
inline void RemoveTree(LocalStorage &storage, const std::string &path)
{
    // A file lists no names, and a directory is not removed as a file: one call takes either.
    for (const std::string &name : storage.List(path))
    {
        RemoveTree(storage, path + "/" + name);
    }
    storage.Remove(path);
    storage.RemoveDirectory(path);
}

/**
 * A directory's path as MakeDirectory() and RemoveDirectory() take it.
 * @param directory the path, ending in a slash
 * @return the path without that slash
 */
inline std::string WithoutTrailingSlash(const std::string &directory)
{
    return directory.substr(0, directory.size() - 1);
}
