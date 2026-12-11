// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "xmb/XmbCategory.h"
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

/**
 * A save as XmbGames() lists it, with what a test looks at.
 * @param subtitle its subtitle, which is its row's description too
 * @param downloaded whether the console has the cloud's copy
 * @param modified when it was stored, as Drive gives it
 */
XmbSave ListedSave(const std::string &name, const std::string &title, const std::string &subtitle,
                   bool downloaded, const std::string &modified = "2026-01-01T10:00:00.000Z");

/**
 * Two games whose saves sort apart in every order. By title, newest first, the keys go: Alpha's
 * Zeta 0, Alpha's Beta 1, beta's Alpha 2.
 */
std::vector<XmbGame> SortableGames();

/**
 * A Game column's file like the system's: the utility in two views, as multi-line elements.
 * @param end the file's line end
 * @param utility false to leave the utility out, so the folder goes first in the root
 */
std::string GameColumn(const std::string &end, bool utility = true);

/**
 * A text with another put in after the first place of a third.
 * @param after the text to put it after; the text stays as it is when it lacks it
 * @param added the text put in
 */
std::string WithAfter(const std::string &text, const std::string &after, const std::string &added);

/** The edit that puts the app's folder in. */
CategoryEdit InsertFolder(const std::string &category);
