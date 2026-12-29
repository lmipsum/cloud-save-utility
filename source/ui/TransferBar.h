// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "drive/GoogleDrive.h"

class SyncDialog;

/**
 * The lower progress bar of the sync dialog, as GoogleDrive moves a file by itself; the dialog
 * leaves it alone while it shows no such bar. The bar's text stays the save's, as the sync sets it.
 * For the sync thread only.
 * @param dialog the dialog the bar is on, which must outlive what this returns
 * @return what GoogleDrive calls as the file moves
 */
TransferDisplay MakeTransferBar(SyncDialog &dialog);
