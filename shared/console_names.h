// SPDX-License-Identifier: GPL-3.0-or-later
// The console's own names the app and the plugins both use: a USB device's folder and the files of
// a save folder as the system names them. C and C++ include it alike.

#ifndef CSU_CONSOLE_NAMES_H
#define CSU_CONSOLE_NAMES_H

// A USB device's folder: this, then the device's 3 digits.
#define CONSOLE_USB_DEVICE_PREFIX "/dev_usb"
// A save folder's parameters, which name the game and whose the save is.
#define CONSOLE_PARAM_SFO_FILE "PARAM.SFO"
// The icon the XMB shows of a save folder, and of a game or the app by their own folder.
#define CONSOLE_ICON_FILE "ICON0.PNG"

#endif
