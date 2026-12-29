// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "TestConsole.h"
#include "XmbFixtures.h"

#include "xmb/CategoryFileWriter.h"
#include "xmb/XmbCategory.h"
#include "xmb/XmbLists.h"
#include "csu_paths.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

TEST(XmbFolderGoesAfterTheSavedDataUtilityOnce)
{
    const std::string entry = XmbCategoryEntry(kXmbPlace);
    std::string category =
        "<XMBML>\r\n\t<View id=\"root\">\r\n\t\t<Items>\r\n"
        "\t\t\t<Query class=\"type:x-xmb/folder-pixmap\"\r\n"
        "\t\t\t\tkey=\"seg_sdps3\"\r\n\t\t\t\tsrc=\"#seg_sdps3\"\r\n\t\t\t\t/>\r\n"
        "\t\t\t<Query key=\"seg_welcome\"/>\r\n";
    CHECK(AddXmbCategoryEntry(category, entry));
    const std::size_t utility = category.find("key=\"seg_sdps3\"");
    const std::size_t ours = category.find("key=\"csu_root\"");
    CHECK(utility < ours && ours < category.find("key=\"seg_welcome\""));
    // The file's own line ends.
    CHECK(category.find("/>\r\n\t\t\t<Query class=\"type:x-xmb/folder-pixmap\" key=\"csu_root\"") !=
          std::string::npos);
    CHECK(!AddXmbCategoryEntry(category, entry));
    // Every view that lists the utility gets the folder, as the XMB shows one or another.
    std::string twoViews = "<View id=\"root\"><Items><Query key=\"seg_sdps3\"/>\n"
                           "<View id=\"root_for_BDU\"><Items><Query key=\"seg_sdps3\"/>\n";
    CHECK(AddXmbCategoryEntry(twoViews, entry));
    CHECK(twoViews.find("csu_root") != twoViews.rfind("csu_root"));
    // Without the utility it goes first; without the Game column's view, nowhere.
    std::string bare = "<View id=\"root\">\n\t\t<Items>\n\t\t\t<Query key=\"seg_gamedata\"/>\n";
    CHECK(AddXmbCategoryEntry(bare, entry));
    CHECK(bare.find("csu_root") < bare.find("seg_gamedata"));
    std::string none = "<XMBML></XMBML>";
    CHECK(!AddXmbCategoryEntry(none, entry));
}

namespace
{
/** The folder's element as an older version wrote it, its list at another address. */
const char kOlderElement[] = "<Query class=\"type:x-xmb/folder-pixmap\" key=\"csu_root\" "
                             "src=\"xmb://localhost/dev_hdd0/xmlhost/game_plugin/"
                             "csu_menu.xml#csu_menu_view\"/>";

/** Whether taking the folder out refuses the file and offers nothing to write. */
bool Refused(const std::string &category)
{
    const CategoryEdit edit = RemoveXmbCategoryEntries(category);
    return edit.change == CategoryChange::Refused && edit.content.empty();
}

/** How often a text is in another. */
std::size_t Occurrences(const std::string &text, const std::string &part)
{
    std::size_t count = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1))
    {
        ++count;
    }
    return count;
}
} // namespace

TEST(XmbFolderComesOutExactlyAsItWentInWithEitherLineEnd)
{
    const std::string entry = XmbCategoryEntry(kXmbPlace);
    for (const std::string &end : {std::string("\r\n"), std::string("\n")})
    {
        for (const bool utility : {true, false})
        {
            const std::string original = GameColumn(end, utility);
            const CategoryEdit in = InsertXmbCategoryEntry(original, entry);
            CHECK(in.change == CategoryChange::Changed);
            // One folder in each view that lists the utility, or first in the root's own.
            CHECK_EQUAL(static_cast<std::size_t>(utility ? 2 : 1),
                        Occurrences(in.content, "csu_root"));
            CHECK(in.content.find(end + "\t\t\t" + entry) != std::string::npos);
            const CategoryEdit out = RemoveXmbCategoryEntries(in.content);
            CHECK(out.change == CategoryChange::Changed);
            CHECK(out.content == original);
            // Done again, neither has anything to write.
            CHECK(InsertXmbCategoryEntry(in.content, entry).change == CategoryChange::Unchanged);
            const CategoryEdit again = RemoveXmbCategoryEntries(out.content);
            CHECK(again.change == CategoryChange::Unchanged);
            CHECK(again.content.empty());
        }
    }
}

TEST(XmbFolderOfOneViewOrOfAnOlderVersionComesOutToo)
{
    const std::string original = GameColumn("\r\n");
    // One view only, as when the other view was edited by hand.
    const std::string one = WithAfter(original, "src=\"#seg_sdps3\"\r\n\t\t\t\t/>",
                                      "\r\n\t\t\t" + XmbCategoryEntry(kXmbPlace));
    CHECK(Occurrences(one, "csu_root") == 1);
    CHECK(RemoveXmbCategoryEntries(one).content == original);
    // Another list address, as an older version wrote it.
    std::string older = original;
    CHECK(AddXmbCategoryEntry(older, kOlderElement));
    const CategoryEdit out = RemoveXmbCategoryEntries(older);
    CHECK(out.change == CategoryChange::Changed);
    CHECK_EQUAL(original, out.content);
}

TEST(XmbFolderOfAnOlderVersionIsReplacedByTheCurrentOne)
{
    const std::string original = GameColumn("\r\n");
    const std::string entry = XmbCategoryEntry(kXmbPlace);
    std::string older = original;
    CHECK(AddXmbCategoryEntry(older, kOlderElement));

    const CategoryEdit in = InsertXmbCategoryEntry(older, entry);

    CHECK(in.change == CategoryChange::Changed);
    CHECK(in.content == InsertXmbCategoryEntry(original, entry).content);
    CHECK(in.content.find(kOlderElement) == std::string::npos);
}

TEST(XmbFolderComesOutAndEveryChangeOfAnotherToolStaysByteForByte)
{
    const std::string original = GameColumn("\r\n");
    const CategoryEdit in = InsertXmbCategoryEntry(original, XmbCategoryEntry(kXmbPlace));
    const std::string utilityEnd = "src=\"#seg_sdps3\"\r\n\t\t\t\t/>";
    const std::string before = "\r\n\t\t\t<Query key=\"tool_before\"/>";
    const std::string after = "\r\n\t\t\t<Query key=\"tool_after\"/>";
    const std::string comment = "<!-- another tool -->\r\n";
    // Lines another tool put directly before and after the folder, and a comment at the top.
    std::string edited = WithAfter(in.content, utilityEnd, before);
    edited = WithAfter(edited, "#csu_folder_view\"/>", after);
    edited = WithAfter(edited, "<XMBML version=\"1.0\">\r\n", comment);
    std::string expected = WithAfter(original, utilityEnd, before + after);
    expected = WithAfter(expected, "<XMBML version=\"1.0\">\r\n", comment);
    const CategoryEdit out = RemoveXmbCategoryEntries(edited);
    CHECK(out.change == CategoryChange::Changed);
    CHECK(out.content == expected);
}

TEST(XmbFolderIsLeftInAFileNotAsTheAppWroteItAndNothingIsWritten)
{
    const std::string original = GameColumn("\r\n");
    const std::string element = XmbCategoryEntry(kXmbPlace);
    const std::string installed = InsertXmbCategoryEntry(original, element).content;
    const auto replaced = [&installed, &element](const std::string &by)
    {
        std::string changed = installed;
        changed.replace(changed.find(element), element.size(), by);
        return changed;
    };
    // An attribute more, another class or form, an element not ended, a broken address.
    CHECK(Refused(replaced(element.substr(0, element.size() - 2) + " attr=\"csu_root\"/>")));
    CHECK(Refused(replaced("<Query class=\"type:x-xmb/folder\" key=\"csu_root\" src=\"#x\"/>")));
    CHECK(Refused(replaced("<Query key=\"csu_root\" class=\"type:x-xmb/folder-pixmap\"/>")));
    CHECK(Refused(replaced(element.substr(0, element.size() - 2))));
    CHECK(Refused(replaced(element.substr(0, element.size() - 3) + "<\"/>")));
    // The key in the list's address, in a comment, in another element, or as text.
    std::string keyInSource = kOlderElement;
    keyInSource.replace(keyInSource.find("csu_menu.xml"), 9, "csu_root");
    CHECK(Refused(replaced(keyInSource)));
    CHECK(Refused(replaced("<!--" + element + "-->")));
    CHECK(Refused(WithAfter(original, "<XMBML version=\"1.0\">", "<!-- csu_root -->")));
    CHECK(Refused(WithAfter(original, "\t\t\t\tkey=\"seg_gamedata\"", "\r\n\t\t\t" + element)));
    CHECK(Refused(
        WithAfter(installed, "<XMBML version=\"1.0\">", "<![CDATA[\r\n\t\t\t" + element + "]]>")));
    // Another indentation or line end than the app's.
    std::string spaces = installed;
    spaces.replace(spaces.find("\t\t\t" + element), 3, "    ");
    CHECK(Refused(spaces));
    std::string lf = installed;
    lf.replace(lf.find("\r\n\t\t\t" + element), 2, "\n");
    CHECK(Refused(lf));
    // No Game column: empty, or of a size no Game column has.
    CHECK(Refused(""));
    CHECK(Refused(installed + std::string(1024 * 1024, ' ')));
    // Installing leaves such a file alone too, and one without a place for the folder.
    CHECK(InsertXmbCategoryEntry(replaced("<!--" + element + "-->"), element).change ==
          CategoryChange::Refused);
    CHECK(InsertXmbCategoryEntry("<XMBML></XMBML>", element).change == CategoryChange::Refused);
}

TEST(XmbFolderWithAnEscapedAddressComesOutAndAShortFileIsRefused)
{
    const std::string original = GameColumn("\n");
    std::string escaped = original;
    CHECK(AddXmbCategoryEntry(
        escaped, XmbCategoryElement("xmb://localhost/dev_hdd0/a&amp;b/f.xml#v&quot;w")));
    CHECK(RemoveXmbCategoryEntries(escaped).content == original);
    const std::string installed = InsertFolder(original).content;
    // Read short, or two documents in one: not a Game column.
    CHECK(Refused(installed.substr(0, installed.size() / 2)));
    CHECK(Refused(installed.substr(0, installed.rfind("</XMBML>") + 4)));
    CHECK(Refused(installed + installed));
    CHECK(InsertFolder(original.substr(0, original.size() - 10)).change == CategoryChange::Refused);
}
