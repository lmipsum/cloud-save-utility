// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

#include <ctime>
#include <string>
#include <vector>

/** Where every user of the console is a directory, named by the user's number. */
const std::string usersDirectory = "/dev_hdd0/home";

/** Where the console copies saves to on a USB device, under the device's root. */
const char usbSavedataDirectory[] = "/PS3/SAVEDATA";

/**
 * A USB device's savedata folder.
 * @param device the 3 digits of its /dev_usb name
 */
std::string UsbSavedataDirectory(const std::string &device);

/**
 * A user's savedata directory on the console.
 * @param user the user's folder name under /dev_hdd0/home, such as "00000001"
 * @return the directory
 */
std::string SavedataDirectory(const std::string &user);

/** A save folder on the console. */
struct LocalSave
{
    /** The folder's name in the savedata directory. */
    std::string name;
    /** The files in it, sorted by name. */
    std::vector<std::string> files;
    /**
     * Every file's name, size and time of change: it stays the same while the save does, so
     * the save needs no reading to tell that.
     */
    std::string fingerprint;
    /** When a file in it last changed; 0 when it has none. */
    std::time_t modified = 0;
    /** Its files' sizes together. */
    unsigned long long bytes = 0;
};

/** Finds what there is to back up of one user: the save folders. */
class SaveScanner
{
  public:
    /**
     * @param storage the console's hard disk
     * @param savedata the user's savedata directory
     */
    SaveScanner(const LocalStorage &storage, const std::string &savedata);

    /** The user's save folders, sorted by name. */
    std::vector<LocalSave> Scan() const;
    /**
     * The save folders' names alone, sorted, which a single listing gives; never the app's own
     * save (save_folder_is_apps()).
     */
    std::vector<std::string> Names() const;
    /**
     * One save folder as it is now.
     * @param name the folder's name in the savedata directory
     * @return the save; without files when the folder is empty or not there
     */
    LocalSave ScanSave(const std::string &name) const;

  private:
    const LocalStorage &m_storage;
    const std::string m_savedata;
};
