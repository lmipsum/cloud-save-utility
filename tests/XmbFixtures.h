// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "xmb/XmbLists.h"

#include <string>
#include <vector>

/** Where the tests' logged-in user's lists go, and how their rows start the app. */
extern const XmbPlace kXmbPlace;
/** The lists a user signed out sees. */
extern const XmbPlace kSignedOutPlace;
/** The view the lists show before the user chose one. */
extern const XmbView kNewestByTitle;

/** Whether a list's table of the key shows the icon. */
bool TableHasIcon(const std::string &list, const std::string &key, const std::string &icon);

/** A save as XmbGames() lists it, with what a test looks at; its description is its subtitle. */
XmbSave ListedSave(const std::string &name, const std::string &title, const std::string &subtitle,
                   bool downloaded, const std::string &modified = "2026-01-01T10:00:00.000Z");

/**
 * Two games whose saves sort apart in every order. By title, newest first, the keys go: Alpha's
 * Zeta 0, Alpha's Beta 1, beta's Alpha 2.
 */
std::vector<XmbGame> SortableGames();
