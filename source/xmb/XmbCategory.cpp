// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb/XmbCategory.h"

#include <cstring>
#include <vector>

namespace
{
// The Saved Data Utility for PS3 saves in category_game.xml, a folder-pixmap Query in the root view
// and others (webMAN MOD ships a copy of the file:
// https://github.com/aldostools/webMAN-MOD/blob/master/_Projects_/updater/pkgfiles/USRDIR/xmb/category_game.xml);
// the folder goes after it.
const char kSavedDataUtilityKey[] = "key=\"seg_sdps3\"";
// The app's element around its key and its list file's address, which differs between versions and
// places.
const char kElementHead[] = "<Query class=\"type:x-xmb/folder-pixmap\" key=\"";
const char kElementSource[] = "\" src=\"";
const char kElementEnd[] = "\"/>";
// What AddXmbCategoryEntry() puts before the element, after the file's own line end.
const char kIndentation[] = "\t\t\t";
// The system's file is some 34 KB; one far bigger, or empty, is not a Game column.
const std::size_t kMaxCategoryBytes = 1024 * 1024;
// What the Game column is made of: an edit may add or take away only the app's own lines, so the
// number of each of these must stay as it was, the app's own queries aside.
const char *const kSystemMarkers[] = {kSavedDataUtilityKey, "<View",  "</View>", "<Items>",
                                      "</Items>",           "<XMBML", "</XMBML>"};
const char kQuery[] = "<Query";
// A whole Game column: one document, its root view, and nothing but blanks after its end, so that
// a file read short is never taken for one.
const char kDocumentStart[] = "<XMBML";
const char kDocumentEnd[] = "</XMBML>";
const char kRootView[] = "<View id=\"root\">";
const char kBlanks[] = " \t\r\n";

/** The file's line end, as AddXmbCategoryEntry() follows it. */
std::string LineEnd(const std::string &category)
{
    return category.find("\r\n") != std::string::npos ? "\r\n" : "\n";
}

/** How often a text is in the file. */
std::size_t Count(const std::string &category, const char *text)
{
    std::size_t count = 0;
    for (std::size_t at = category.find(text); at != std::string::npos;
         at = category.find(text, at + std::strlen(text)))
    {
        ++count;
    }
    return count;
}

/** Whether the file is a whole Game column, of a size one has. */
bool IsWholeGameColumn(const std::string &category)
{
    const std::size_t end = category.find_last_not_of(kBlanks);
    return !category.empty() && category.size() <= kMaxCategoryBytes &&
           Count(category, kDocumentStart) == 1 && Count(category, kDocumentEnd) == 1 &&
           category.find(kRootView) != std::string::npos && end != std::string::npos &&
           end + 1 >= std::strlen(kDocumentEnd) &&
           category.compare(end + 1 - std::strlen(kDocumentEnd), std::strlen(kDocumentEnd),
                            kDocumentEnd) == 0;
}

/** Whether a place in the file is between an opening text and its closing one, as in a comment. */
bool Inside(const std::string &category, std::size_t at, const char *open, const char *close)
{
    const std::size_t opened = category.rfind(open, at);
    if (opened == std::string::npos)
    {
        return false;
    }
    const std::size_t closed = category.rfind(close, at);
    return closed == std::string::npos || closed < opened;
}

/** Whether a place in the file is inside a tag, as between another element's attributes. */
bool InsideTag(const std::string &category, std::size_t at)
{
    if (at == 0)
    {
        return false;
    }
    const std::size_t opened = category.rfind('<', at - 1);
    const std::size_t closed = category.rfind('>', at - 1);
    return opened != std::string::npos && (closed == std::string::npos || closed < opened);
}

/** A part of the file: where it starts, and how long it is. */
struct Span
{
    std::size_t start;
    std::size_t size;
};

/**
 * The app's line around one place of its key: the line end and indentation before the element,
 * and the element.
 * @param key where the key is in the file
 * @param before the line end and indentation the app puts before its element
 * @param line receives the line
 * @return false when the key there is not the key of an element just as the app writes it, at a
 *         place where the app puts one
 */
bool AppLine(const std::string &category, std::size_t key, const std::string &before, Span &line)
{
    const std::string head = std::string(kElementHead) + xmbCategoryKey + kElementSource;
    const std::size_t keyOffset = std::strlen(kElementHead);
    if (key < keyOffset)
    {
        return false;
    }
    const std::size_t element = key - keyOffset;
    if (category.compare(element, head.size(), head) != 0)
    {
        return false;
    }
    const std::size_t source = element + head.size();
    const std::size_t quote = category.find('"', source);
    if (quote == std::string::npos || quote == source ||
        category.find_first_of("<>", source) < quote ||
        category.compare(quote, std::strlen(kElementEnd), kElementEnd) != 0)
    {
        return false;
    }
    if (element < before.size() ||
        category.compare(element - before.size(), before.size(), before) != 0)
    {
        return false;
    }
    const std::size_t start = element - before.size();
    if (Inside(category, start, "<!--", "-->") || Inside(category, start, "<![CDATA[", "]]>") ||
        InsideTag(category, start))
    {
        return false;
    }
    line = Span{start, quote + std::strlen(kElementEnd) - start};
    return true;
}

/** The file without these parts, which are in its order and apart. */
std::string Without(const std::string &category, const std::vector<Span> &lines)
{
    std::string kept;
    std::size_t from = 0;
    for (const Span &line : lines)
    {
        kept.append(category, from, line.start - from);
        from = line.start + line.size;
    }
    kept.append(category, from, std::string::npos);
    return kept;
}

/**
 * Checks, apart from how it was made, that the result is the file without exactly the app's lines,
 * and that the Game column's own entries and views are all still there.
 * @param category the file
 * @param result the file as the edit left it
 * @param lines the app's lines, in the file's order
 */
bool IsFileWithoutLines(const std::string &category, const std::string &result,
                        const std::vector<Span> &lines)
{
    std::size_t removed = 0;
    std::size_t from = 0;
    std::size_t at = 0;
    for (const Span &line : lines)
    {
        if (line.start < from ||
            result.compare(at, line.start - from, category, from, line.start - from) != 0)
        {
            return false;
        }
        at += line.start - from;
        from = line.start + line.size;
        removed += line.size;
    }
    if (result.compare(at, std::string::npos, category, from, std::string::npos) != 0 ||
        result.size() != category.size() - removed || result.empty() ||
        result.find(xmbCategoryKey) != std::string::npos)
    {
        return false;
    }
    for (const char *marker : kSystemMarkers)
    {
        if (Count(result, marker) != Count(category, marker))
        {
            return false;
        }
    }
    return Count(result, kQuery) + lines.size() == Count(category, kQuery);
}
} // namespace

std::string XmbCategoryElement(const std::string &source)
{
    return kElementHead + std::string(xmbCategoryKey) + kElementSource + source + kElementEnd;
}

bool AddXmbCategoryEntry(std::string &category, const std::string &entry)
{
    if (category.find(std::string("key=\"") + xmbCategoryKey + "\"") != std::string::npos)
    {
        return false;
    }
    const std::string line = LineEnd(category) + kIndentation + entry;
    bool added = false;
    // Every view of the Game column that lists the utility, as the XMB shows one or another.
    for (std::size_t utility = category.find(kSavedDataUtilityKey); utility != std::string::npos;
         utility = category.find(kSavedDataUtilityKey, utility + 1))
    {
        const std::size_t end = category.find("/>", utility);
        if (end != std::string::npos)
        {
            category.insert(end + 2, line);
            added = true;
        }
    }
    if (added)
    {
        return true;
    }
    const std::size_t root = category.find(kRootView);
    const std::size_t items =
        root == std::string::npos ? std::string::npos : category.find("<Items>", root);
    if (items == std::string::npos)
    {
        return false;
    }
    category.insert(items + std::string("<Items>").size(), line);
    return true;
}

CategoryEdit RemoveXmbCategoryEntries(const std::string &category)
{
    const CategoryEdit refused{CategoryChange::Refused, std::string()};
    if (!IsWholeGameColumn(category))
    {
        return refused;
    }
    const std::string before = LineEnd(category) + kIndentation;
    std::vector<Span> lines;
    for (std::size_t key = category.find(xmbCategoryKey); key != std::string::npos;
         key = category.find(xmbCategoryKey, key + 1))
    {
        Span line{0, 0};
        if (!AppLine(category, key, before, line) ||
            (!lines.empty() && line.start < lines.back().start + lines.back().size))
        {
            return refused;
        }
        lines.push_back(line);
    }
    if (lines.empty())
    {
        return CategoryEdit{CategoryChange::Unchanged, std::string()};
    }
    const std::string result = Without(category, lines);
    if (!IsFileWithoutLines(category, result, lines))
    {
        return refused;
    }
    return CategoryEdit{CategoryChange::Changed, result};
}

CategoryEdit InsertXmbCategoryEntry(const std::string &category, const std::string &entry)
{
    const CategoryEdit refused{CategoryChange::Refused, std::string()};
    const CategoryEdit present = RemoveXmbCategoryEntries(category);
    if (present.change == CategoryChange::Refused)
    {
        // The file is not as the app knows it, which it then leaves alone.
        return refused;
    }
    // Lines of the app's already there are put in anew: a version that names another list file
    // leaves its own behind.
    const std::string without =
        present.change == CategoryChange::Changed ? present.content : category;
    std::string added = without;
    if (!AddXmbCategoryEntry(added, entry))
    {
        return refused;
    }
    // Taken out again, the app's lines must give back the file as it was, byte for byte.
    const CategoryEdit undone = RemoveXmbCategoryEntries(added);
    if (undone.change != CategoryChange::Changed || undone.content != without)
    {
        return refused;
    }
    // The same lines in the same places, as after every run but the first: nothing to write.
    return added == category ? CategoryEdit{CategoryChange::Unchanged, std::string()}
                             : CategoryEdit{CategoryChange::Changed, added};
}
