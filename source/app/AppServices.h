// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What every part of a run works through: the Google sign-in and Drive, the dialog, the clock,
 * whether the app is closing and whether the launcher plugin runs. main.cpp makes each once, in the
 * order they need each other, and hands them over, so that no part reaches for a global of its own.
 */
#pragma once

#include "auth/GoogleDeviceAuth.h"
#include "drive/GoogleDrive.h"
#include "sync/Clock.h"
#include "ui/SyncDialog.h"

#include <atomic>

const unsigned int microsecondsPerSecond = 1000000;
/** How often a wait checks whether the user has closed the sign-in message. */
const unsigned int backPollMicroseconds = 100000;

/**
 * Whether the launcher plugin runs, and so can show notifications and register the saves a run
 * downloads: it is set up unchanged since the console started, and has taken every notification so
 * far.
 */
struct LauncherStatus
{
    bool runs = false;
};

/** The services a run's parts share; each refers to the one object main.cpp made. */
struct AppServices
{
    GoogleDeviceAuth &auth;
    GoogleDrive &drive;
    SyncDialog &dialog;
    const Clock &clock;
    /** Set once the app is closing; the app thread and the main thread both use it. */
    const std::atomic<int> &closing;
    LauncherStatus &launcher;
};
