// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <string>

/**
 * The ID of the game a save belongs to, which every save folder's name starts with.
 * @param save the save folder's name
 * @return the ID, such as "BCES00078"
 */
std::string TitleId(const std::string &save);

/**
 * A game's title as the user sees it, cleaned as GameLabel() cleans it.
 * @param titleId the game's ID
 * @param title the game's title; may be empty
 * @return the cleaned title; the ID as it is when the cleaned title is empty
 */
std::string GameName(const std::string &titleId, const std::string &title);

/**
 * How the user sees a game named. A title from the cloud may be anything, so it is cleaned first:
 * its control characters (bytes below 0x20, and 0x7F) go, then the spaces at either end, then it
 * is cut to 127 bytes, the longest TITLE a PARAM.SFO holds, where a UTF-8 character starts
 * (CutText()), and spaces the cut leaves at its end go too. Other bytes, UTF-8 or not, stay as
 * they are.
 * @param titleId the game's ID, used as it is
 * @param title the game's title; may be empty
 * @return the cleaned title, a space and the ID in brackets, such as
 *         "Heavenly Sword (BCES00078)"; the ID alone when the cleaned title is empty
 */
std::string GameLabel(const std::string &titleId, const std::string &title);

/**
 * A text cut to a number of bytes where a UTF-8 character starts, so no character is cut in two.
 * @param text the text
 * @param bytes the most bytes it may keep
 * @return the text, or as much of it as fits
 */
std::string CutText(const std::string &text, std::size_t bytes);

/** Whether a comes before b from A to Z, whatever the letters' case. */
bool LessIgnoringCase(const std::string &a, const std::string &b);
