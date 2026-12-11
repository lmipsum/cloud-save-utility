// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <string>

/**
 * The key of the app's folder in category_game.xml, by which its line is told from the system's.
 */
const char xmbCategoryKey[] = "csu_root";

/**
 * The app's element of category_game.xml, its folder in the Game column.
 * @param source the address of the folder's list, escaped for XML
 * @return the element, without the indentation and line end that go before it
 */
std::string XmbCategoryElement(const std::string &source);

/**
 * Puts the app's folder in category_game.xml, after the Saved Data Utility for PS3 saves in
 * every view that lists it, or first in the Game column's own view when none does; the file's own
 * line ends are kept. It checks nothing of the result: it is InsertXmbCategoryEntry()'s building
 * block, and what is to be written comes from that.
 * @param category the file's content; changed in place
 * @param entry the element XmbCategoryEntry() gives
 * @return false when the folder is in it already, or the file has no place for it
 */
bool AddXmbCategoryEntry(std::string &category, const std::string &entry);

/** What an edit of category_game.xml came to, which decides whether the flash is written. */
enum class CategoryChange
{
    /** The content differs from the file's by exactly the app's lines, and may be written. */
    Changed,
    /** The file is as the edit would leave it: nothing is to be written. */
    Unchanged,
    /** The file is not as the app knows it, so it is not written at all. */
    Refused,
};

/** An edit of category_game.xml, and the content to write when it changed the file. */
struct CategoryEdit
{
    CategoryChange change;
    std::string content;
};

/**
 * Takes the app's folder out of category_game.xml: exactly what AddXmbCategoryEntry() put in, its
 * line end and indentation with each of its elements, in every view it is in, whatever list file
 * an older version had it open. Since a wrong system file can keep the console from starting,
 * anything unexpected refuses the edit as a whole rather than guess: a file that is not a whole
 * Game column (one document of a sane size, with its root view, ending in its end tag), the key
 * anywhere else than as the key of an element just as the app writes it (another attribute, another
 * form, inside a comment or another element), or a result that is not the file without those
 * lines, with every system entry and view still there.
 * @param category the file's content, as the system has it now
 * @return the file without the app's lines; Unchanged when it has none
 */
CategoryEdit RemoveXmbCategoryEntries(const std::string &category);

/**
 * Puts the app's folder in category_game.xml as AddXmbCategoryEntry() does, and checks the result
 * as RemoveXmbCategoryEntries() checks a file: only a content that is the file plus exactly the
 * app's lines, which taking them out again gives back byte for byte, may be written.
 * @param category the file's content, as the system has it now
 * @param entry the element XmbCategoryEntry() gives
 * @return the file with the folder, the app's lines of another version taken out; Unchanged when
 *         it has these very lines in their places already, Refused when it is not as the app
 *         knows it or has no place for the folder
 */
CategoryEdit InsertXmbCategoryEntry(const std::string &category, const std::string &entry);
