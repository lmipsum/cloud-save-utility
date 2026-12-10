// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The app's own words for what stops a run and for what it asks, which more than one part of a run
 * tells the user: kept in one place, so that the same cause reads the same wherever it shows.
 */
#pragma once

const char targetUnknownMessage[] = "This PS3's or the user's ids cannot be read, so saves of "
                                    "other users are downloaded as they are.";

const char driveFullMessage[] = "Your Google storage is full, so some saves were not backed up. "
                                "Free up space in Google Drive, then sync again.";
const char driveUnreachableMessage[] = "Cannot reach Google Drive. Check the network.";
const char driveRefusedMessage[] = "Google Drive refused a request. Try again later.";
const char signInExpiredMessage[] =
    "The Google sign-in is no longer valid. Sign out, then sign in again.";
const char localFileMessage[] =
    "Cloud Save Utility cannot write to the PS3 hard disk. Check the free space.";
const char unknownUserMessage[] = "Cloud Save Utility cannot tell which user is logged in.";
const char saveOutOfPlaceMessage[] =
    "The sync stopped: a save could not be put back. Start Cloud Save Utility again to restore it.";

/**
 * What the app asks before it takes its part of the system off the console, and before a restart.
 */
const char uninstallQuestion[] =
    "Remove Cloud Save Utility's XMB entries and helper from this PS3? You "
    "can then delete the application.";
const char restartQuestion[] = "Restart the PS3 now?";
/** What shows while the uninstall waits for the launcher to tear down. */
const char teardownWaiting[] = "Please wait.";
const char launcherSetUp[] = "Cloud Save Utility has set up its XMB helper. ";
