// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Where the console's save folders are, and where the app writes a USB device's before they take
 * their place.
 */
#include "Check.h"

#include "sync/SaveScanner.h"

#include <string>

TEST(AUsbDevicesSaveWritesGoBesideItsSavedataFolder)
{
    const std::string writes = UsbSaveWritesDirectory("/dev_usb006/PS3/SAVEDATA");

    CHECK_EQUAL(std::string("/dev_usb006/PS3/CSU_SAVE_WRITES"), writes);
}

TEST(AFolderThatIsNoUsbDevicesSavedataHasNoSaveWrites)
{
    const std::string writes = UsbSaveWritesDirectory("/dev_hdd0/home/00000001/savedata");

    CHECK(writes.empty());
}
