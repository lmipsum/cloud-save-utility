// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"

#include <ctime>
#include <string>
#include <vector>

/** Where the console copies saves to on a USB device, under the device's root. */
const char usbSavedataDirectory[] = "/PS3/SAVEDATA";

/**
 * A USB device's savedata folder.
 * @param device the 3 digits of its /dev_usb name
 */
std::string UsbSavedataDirectory(const std::string &device);

/**
 * Where the app writes save folders whole on a USB device before they take their place in its
 * savedata folder, under the device's root: on the device, as a folder moves only within its
 * device, and beside PS3/SAVEDATA, where the system lists nothing.
 */
const char usbSaveWritesDirectory[] = "/PS3/CSU_SAVE_WRITES";

/**
 * The folder the app writes a USB device's save folders in before they take their place
 * (usbSaveWritesDirectory).
 * @param savedata the device's savedata folder, as UsbSavedataDirectory() gives it
 * @return the folder; empty when savedata is no USB device's savedata folder
 */
std::string UsbSaveWritesDirectory(const std::string &savedata);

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

    /**
     * Whether the folder is a save: one with its PARAM.SFO, as the system lists saves. Any other,
     * such as an empty folder, is never uploaded, and counts as gone from the console.
     */
    bool IsSave() const;
};

/** Finds what there is to back up of one user: the saves (LocalSave::IsSave()). */
class SaveScanner
{
  public:
    /**
     * @param storage the console's hard disk
     * @param savedata the user's savedata directory
     */
    SaveScanner(const LocalStorage &storage, const std::string &savedata);

    /** The user's saves, sorted by name: the folders that are saves (LocalSave::IsSave()). */
    std::vector<LocalSave> Scan() const;
    /**
     * The folders' names alone, sorted, which a single listing gives, saves or not; never the
     * app's own save (save_folder_is_app_save()).
     */
    std::vector<std::string> Names() const;
    /**
     * One save folder as it is now.
     * @param name the folder's name in the savedata directory
     * @return the folder; without files when it is empty or not there, and no save
     *         (LocalSave::IsSave()) without its PARAM.SFO
     */
    LocalSave ScanSave(const std::string &name) const;

  private:
    const LocalStorage &m_storage;
    const std::string m_savedata;
};
