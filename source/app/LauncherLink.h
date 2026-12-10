// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The app's link to the launcher plugin, through which the XMB's rows start the app: putting it in
 * place for Cobra to load, and telling the user what came of something through the plugin's
 * notifications while it runs. Both decide whether the plugin runs (LauncherStatus), which the
 * rest of the run reads.
 */
#pragma once

#include "app/AppServices.h"
#include "console/ConsoleStorage.h"
#include "launcher/LauncherSetup.h"
#include "ui/Notice.h"

/** The plugin the rows start the app through, which Cobra loads as the console starts. */
extern const LauncherPlace launcherPlace;

/**
 * Puts the plugin the XMB's rows start the app through in place. Without Cobra nothing loads it,
 * which the user is told once.
 * @param services the run's services; their launcher status takes whether the plugin runs
 * @param storage the console's hard disk
 * @return whether it changed, so that only a restart of the console loads it
 */
bool PutLauncherInPlace(const AppServices &services, ConsoleStorage &storage);

/**
 * Tells the user what came of something: a notification for a result, while the launcher plugin
 * runs to show it; a dialog for a problem, which should not be missed, or without the plugin. A
 * notification the plugin does not take in time tells the rest of the run that it does not run.
 * @param services the run's services
 * @param storage the console's hard disk
 * @param notice what to tell; nothing for an empty one
 */
void Tell(const AppServices &services, ConsoleStorage &storage, const Notice &notice);
