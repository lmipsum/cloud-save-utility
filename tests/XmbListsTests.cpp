// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "SaveFiles.h"
#include "SyncFixtures.h"
#include "TestCloud.h"
#include "TestConsole.h"
#include "XmbFixtures.h"

#include "sync/CloudSaves.h"
#include "sync/CloudStorage.h"
#include "sync/ParamSfo.h"
#include "ui/CloudSaveText.h"
#include "xmb/XmbLists.h"
#include "xmb/XmbScripts.h"
#include "xmb/XmbView.h"
#include "csu_paths.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

namespace
{
const DateStyle kXmbDates{DateOrder::DayMonthYear, false, 0};

/** A file of the lists; empty when they have none of the name. */
std::string ListFile(const XmbLists &lists, const std::string &name)
{
    for (const XmbFile &file : lists.files)
    {
        if (file.name == name)
        {
            return file.content;
        }
    }
    return std::string();
}
} // namespace

TEST(XmbListsTheSavesWithTheirIcons)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/ICON0.PNG", "icon", kWritten);
    setup.Run();
    Browsing here(setup, setup.console);
    // By name: the game without a known title is named by its ID, which comes first.
    std::vector<XmbGame> games = XmbGames(here.browser, setup.console, kSavedata, kXmbDates);
    CHECK_EQUAL(std::size_t(2), games.size());
    if (games.size() == 2 && games[0].saves.size() == 1 && games[1].saves.size() == 1)
    {
        CHECK_EQUAL(std::string("BLUS00002"), games[0].title);
        CHECK_EQUAL(std::string("Game One"), games[1].title);
        CHECK_EQUAL(std::string("BLES00001"), games[1].titleId);
        // On the console without an icon of its own.
        const XmbSave &noIcon = games[0].saves[0];
        CHECK(noIcon.downloaded && noIcon.icon.empty());
        // On the console with its icon.
        const XmbSave &withIcon = games[1].saves[0];
        CHECK_EQUAL(std::string("Game One"), withIcon.title);
        // The game's ID is on its folder's row, not the save's.
        CHECK(withIcon.info.find("BLES00001") == std::string::npos);
        CHECK(withIcon.downloaded);
        CHECK_EQUAL(std::string(kSave) + "/ICON0.PNG", withIcon.icon);
        // Without a subtitle of its own the save goes by its folder's name.
        const CloudSave &cloudSave = here.browser.Save("BLES00001-SAVE");
        CHECK_EQUAL(std::string("BLES00001-SAVE"), withIcon.subtitle);
        CHECK_EQUAL(ShownTime(cloudSave.modified, kXmbDates), withIcon.updated);
        CHECK_EQUAL(SizeText(cloudSave.size), withIcon.size);
        CHECK_EQUAL(withIcon.updated + "  " + withIcon.size, withIcon.info);
        CHECK_EQUAL(cloudSave.modified, withIcon.modified);
        CHECK_EQUAL(std::string("BLES00001"), withIcon.titleId);
    }
    else
    {
        CHECK(false);
    }
    // A save the console has otherwise counts as not downloaded, so it shows no icon.
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    Browsing changed(setup, setup.console);
    games = XmbGames(changed.browser, setup.console, kSavedata, kXmbDates);
    CHECK(games.size() == 2 && games[1].saves.size() == 1 && !games[1].saves[0].downloaded &&
          games[1].saves[0].icon.empty());
}

TEST(XmbListsCutTheCloudsLongTextsToAParamSfos)
{
    Setup setup;
    setup.cloud.Store(TestCloudItem{"BLES00009-A.tar", setup.rootId, octetMime, MakeTar({})});
    // A description from elsewhere may be any length; escaped, each of these characters doubles.
    const std::string subtitle(5000, '\t');
    const std::string detail(9000, '\\');
    setup.cloud.SetDescription(setup.ArchiveId("BLES00009-A"), "Game\n" + subtitle + "\n" + detail);
    setup.console.MakeDirectories(kSavedata);
    Browsing browsing(setup, setup.console);
    const std::vector<XmbGame> games =
        XmbGames(browsing.browser, setup.console, kSavedata, kXmbDates);
    CHECK(games.size() == 1 && games[0].saves.size() == 1);
    if (games.size() == 1 && games[0].saves.size() == 1)
    {
        CHECK_EQUAL(std::size_t(127), games[0].saves[0].subtitle.size());
        CHECK_EQUAL(std::size_t(1023), games[0].saves[0].detail.size());
    }
    // So every line of the rows' index fits the launcher plugin's line
    // (plugin/launcher_menu/file_lines.h).
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    std::istringstream index(ListFile(lists, xmbRowsFile));
    std::size_t longest = 0;
    for (std::string line; std::getline(index, line);)
    {
        longest = std::max(longest, line.size());
    }
    CHECK(longest > 2 * 1023 && longest < 4095);
}

TEST(XmbListsKeepEveryIndexAndSelectionLineWithinThePluginsLine)
{
    // Texts from elsewhere of any length, each character one the index or XML escapes.
    const char backslash = 0x5c;
    const std::string longest(6000, backslash);
    const std::string quotes(6000, '"');
    XmbSave odd = ListedSave("BLES00001-" + std::string(5000, 'A'), longest, longest, false);
    odd.info = longest;
    odd.updated = longest;
    odd.size = longest;
    odd.detail = longest;
    XmbSave valid = ListedSave("BLES00001-SAVE", quotes, quotes, false);
    valid.detail = longest;
    const std::vector<XmbGame> games{XmbGame{longest, "BLES00001", {odd, valid}}};
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    std::size_t longestLine = 0;
    for (const auto &listed : lists.files)
    {
        if (listed.name != xmbRowsFile && listed.name.rfind("SELECT_", 0) != 0)
        {
            continue;
        }
        std::istringstream lines(listed.content);
        for (std::string line; std::getline(lines, line);)
        {
            longestLine = std::max(longestLine, line.size());
        }
    }
    CHECK(longestLine > 3000 && longestLine < 4095);
    // The XMB's own row and the index's record of it keep the same title and description, by
    // which the launcher plugin finds the row.
    const std::string saves = ListFile(lists, xmbGamesFile);
    const std::string index = ListFile(lists, xmbRowsFile);
    // The game's title: 127 backslashes on the XMB, escaped to 254 in the index.
    CHECK(saves.find("<String>" + std::string(127, backslash) + "</String>") != std::string::npos);
    const std::string tab(1, '\t');
    CHECK(index.find(tab + std::string(254, backslash) + tab) != std::string::npos);
    // The longest field, the detail, keeps 1023 bytes, escaped to 2046.
    CHECK(index.find(std::string(2046, backslash)) != std::string::npos);
    CHECK(index.find(std::string(2047, backslash)) == std::string::npos);
}

TEST(XmbListsRowsThatStartTheAppThroughTheLauncher)
{
    const XmbLists signedOut = MakeXmbLists(kXmbPlace, false, true, "", {}, kNewestByTitle);
    const std::string signedOutMenu = ListFile(signedOut, xmbMenuFile);
    CHECK(signedOutMenu.find("<String>msg_signin</String>") != std::string::npos);
    CHECK(signedOutMenu.find("msg_sync_with_server") == std::string::npos);
    CHECK(signedOutMenu.find("Cloud Storage") == std::string::npos);
    CHECK(signedOutMenu.find("msg_signout") == std::string::npos);
    CHECK(ListFile(signedOut, xmbRowsFile).empty());
    const XmbSave inCloud =
        ListedSave("BLES00001-SAVE", "Game One (BLES00001)", "Chapter \"3\" & more", false);
    const XmbSave downloaded = ListedSave("BLES00001-AUTO", "Game One (BLES00001)", "Auto", true);
    const XmbSave otherInCloud = ListedSave("BLUS00002-SAVE", "Game Two", "Two", false);
    XmbSave other =
        ListedSave("BLUS00002-AUTO", "Game Two", "Auto", true, "2025-01-01T10:00:00.000Z");
    other.icon = "/dev_hdd0/home/00000001/savedata/BLUS00002-AUTO/ICON0.PNG";
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "3.2 GB / 15 GB",
                                        {XmbGame{"Game One", "BLES00001", {inCloud, downloaded}},
                                         XmbGame{"Game Two", "BLUS00002", {otherInCloud, other}}},
                                        kNewestByTitle, "Name (m•••l@gmail.com)");
    const std::string menu = ListFile(lists, xmbMenuFile);
    const std::string saves = ListFile(lists, xmbSavesFile);
    const std::string games = ListFile(lists, xmbGamesFile);
    CHECK(menu.find("<Pair key=\"title_rsc\"><String>msg_sync_with_server</String>") !=
          std::string::npos);
    CHECK(menu.find("msg_signout") != std::string::npos);
    CHECK(menu.find("msg_signin") == std::string::npos);
    // Only the sync and uninstall rows have descriptions of the app's own, the saves in the cloud
    // tell how full the Google storage is, and the sign-out row the account; the others have none.
    CHECK(menu.find("Syncs your saved data with Google Drive.") != std::string::npos);
    CHECK(menu.find("Removes Cloud Save Utility's XMB entries") != std::string::npos);
    std::size_t infos = 0;
    for (std::size_t at = menu.find("<Pair key=\"info\">"); at != std::string::npos;
         at = menu.find("<Pair key=\"info\">", at + 1))
    {
        ++infos;
    }
    CHECK_EQUAL(std::size_t(4), infos);
    // Under the sign-out row's title, the signed-in Google account, its address masked.
    const std::size_t signOut = menu.find("<Table key=\"csu_signout\">");
    CHECK(menu.find("<Pair key=\"info\"><String>Name (m•••l@gmail.com)</String>", signOut) <
          menu.find("</Table>", signOut));
    // The rows show the system's icons; the app's folder and its Cloud Storage row show the app's
    // pictures of its folder and of the cloud.
    CHECK(menu.find("<String>tex_loading_icon</String>") != std::string::npos);
    CHECK(TableHasIcon(menu, "csu_cloud", kXmbPlace.cloudIcon));
    CHECK(menu.find("<String>tex_Avatar_Default</String>") != std::string::npos);
    // The saves in the cloud come first, sign out last.
    CHECK(menu.find("<String>Cloud Storage</String>") < menu.find("msg_sync_with_server"));
    // The console's own saves are next to the saves in the cloud: the system's Saved Data Utility,
    // which runs no script.
    CHECK(menu.find("<String>Cloud Storage</String>") <
          menu.find("<String>Local Storage</String>"));
    CHECK(menu.find("<String>Local Storage</String>") < menu.find("msg_sync_with_server"));
    CHECK(menu.find("<Query class=\"type:x-xmb/xmlsavedata-ps3\" key=\"csu_local\" "
                    "attr=\"csu_local\"/>") != std::string::npos);
    CHECK(menu.find("csu_local.bat") == std::string::npos);
    // The rows the Local Storage folder took the place of are gone.
    CHECK(menu.find("Copy to Cloud Storage") == std::string::npos);
    CHECK(menu.find("msg_usb") == std::string::npos);
    CHECK(menu.find("csu_usb") == std::string::npos);
    // The saves in the cloud tell how full the Google storage is.
    CHECK(menu.find("<String>3.2 GB / 15 GB</String>") != std::string::npos);
    // The saves are in a folder of their own, in a file of their own, a folder per game, whose
    // saves are in yet another file.
    CHECK(menu.find("src=\"xmb://localhost/dev_hdd0/home/00000001/savedata/CSUT00001-DATA/"
                    "SAVES.XML#") != std::string::npos);
    CHECK(menu.find("Game One") == std::string::npos);
    CHECK(saves.find("<String>Game One</String>") != std::string::npos);
    CHECK(saves.find("<String>BLES00001 | 2 saves</String>") != std::string::npos);
    CHECK(saves.find("<String>BLUS00002 | 2 saves</String>") != std::string::npos);
    // A game's folder shows the icon of the first of its saves that has one, else the system's.
    CHECK(saves.find("<String>item_tex_ps3util</String>") <
          saves.find("<String>Game One</String>"));
    CHECK(saves.find("<Pair key=\"icon\"><String>/dev_hdd0/home/00000001/savedata/BLUS00002-AUTO/"
                     "ICON0.PNG</String>") > saves.find("<String>Game One</String>"));
    CHECK(saves.find("<Pair key=\"icon\"><String>/dev_hdd0/home/00000001/savedata/BLUS00002-AUTO/"
                     "ICON0.PNG</String>") < saves.find("<String>Game Two</String>"));
    CHECK(saves.find("GAMES.XML#csu_game_1_view") != std::string::npos);
    CHECK(saves.find("BLES00001-SAVE") == std::string::npos);
    CHECK(games.find("<View id=\"csu_game_0_view\">") < games.find("Game One (BLES00001)"));
    CHECK(games.find("Game One (BLES00001)") < games.find("<View id=\"csu_game_1_view\">"));
    CHECK(games.find("<String>tex_album_icon</String>") != std::string::npos);
    CHECK(games.find("<String>item_tex_ps3util</String>") != std::string::npos);
    // The saves' keys run on from game to game.
    CHECK(games.find("key=\"csu_save_2\"") > games.find("csu_game_1_view"));
    // The texts are escaped. A save's row starts nothing, as its options menu acts on it.
    CHECK(games.find("Chapter &quot;3&quot; &amp; more") != std::string::npos);
    CHECK(games.find("/play.ps3") == std::string::npos);
    // A row that acts runs its script, which leaves its action and starts the app: webMAN does
    // not write files for the XMB in its user mode, but its scripts do.
    CHECK(menu.find("<String>/play.ps3/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/scripts/csu_sync.bat"
                    "</String>") != std::string::npos);
    bool syncScript = false;
    for (const XmbScript &script : XmbScripts())
    {
        syncScript = syncScript || (script.key == "csu_sync" && script.action == xmbSync);
        CHECK(script.key.rfind("csu_save_", 0) != 0);
    }
    CHECK(syncScript);
    CHECK_EQUAL(std::string("del /dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/act.txt\n"
                            "logfile /dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/act.txt\n"
                            "log sync\ndel /dev_hdd0/tmp/csu/launch\n"
                            "logfile /dev_hdd0/tmp/csu/launch\nlog launch\n"),
                XmbScriptText(kXmbPlace, XmbScript{"csu_sync", xmbSync}));
}

TEST(XmbListsWhoseRowsCannotRunOnlyListTheSaves)
{
    const XmbSave save = ListedSave("BLES00001-SAVE", "Game One", "Save", false);
    const XmbLists lists =
        MakeXmbLists(kXmbPlace, true, false, "", {XmbGame{"Game One", "BLES00001", {save}}},
                     XmbView{XmbSort::Title, XmbGroup::All});
    const std::string menu = ListFile(lists, xmbMenuFile);
    CHECK(menu.find("msg_sync_with_server") == std::string::npos);
    CHECK(menu.find("module-action") == std::string::npos);
    CHECK(menu.find("Cloud Storage") != std::string::npos);
    // The console's own saves are a folder, which runs no script.
    CHECK(menu.find("Local Storage") != std::string::npos);
    CHECK(ListFile(lists, XmbSavesVariant(kNewestByTitle)).find("Game One") != std::string::npos);
    CHECK(ListFile(lists, xmbSavesFile).find("Save") != std::string::npos);
    CHECK(ListFile(lists, xmbSavesFile).find("/play.ps3") == std::string::npos);
}

TEST(TheUninstallRowLeavesItsActionSignedInOrNotAndOnlyWhenRowsRun)
{
    for (const bool signedIn : {true, false})
    {
        const XmbLists lists = MakeXmbLists(kXmbPlace, signedIn, true, "", {}, kNewestByTitle);
        const std::string menu = ListFile(lists, xmbMenuFile);
        CHECK(menu.find("Uninstall Cloud Save Utility") != std::string::npos);
        // An icon a stock firmware has.
        CHECK(menu.find("<String>item_tex_cam_icon</String>") != std::string::npos);
        // The last row.
        CHECK(menu.rfind("key=\"csu_uninstall\"") > menu.rfind("<Item "));
        const std::vector<XmbScript> scripts = XmbScripts();
        const auto script = std::find_if(scripts.begin(), scripts.end(), [](const XmbScript &row)
                                         { return row.key == "csu_uninstall"; });
        CHECK(script != scripts.end());
        if (script != scripts.end())
        {
            CHECK_EQUAL(std::string(xmbUninstall), script->action);
        }
    }
    const XmbLists without = MakeXmbLists(kXmbPlace, true, false, "", {}, kNewestByTitle);
    CHECK(ListFile(without, xmbMenuFile).find("csu_uninstall") == std::string::npos);
}

namespace
{
const XmbSort kAllSorts[] = {XmbSort::DateNewest, XmbSort::Title};
const XmbGroup kAllGroups[] = {XmbGroup::ByTitle, XmbGroup::All};

/** The keys' numbers of the save rows of a class in a text, in their order, such as "0,2,1". */
std::string SaveKeyOrder(const std::string &file,
                         const std::string &rowClass = "type:x-xmb/module-action")
{
    const std::string row = "<Item class=\"" + rowClass + "\" key=\"csu_save_";
    std::string order;
    for (std::size_t at = file.find(row); at != std::string::npos; at = file.find(row, at + 1))
    {
        const std::size_t digits = at + row.size();
        order += (order.empty() ? "" : ",") + file.substr(digits, file.find('"', digits) - digits);
    }
    return order;
}

/** A row's attribute table in a list file; empty when it has none of the key. */
std::string RowTable(const std::string &file, const std::string &key)
{
    const std::size_t start = file.find("<Table key=\"" + key + "\">");
    return start == std::string::npos ? std::string()
                                      : file.substr(start, file.find("</Table>", start) - start);
}

/** Where a file is in the order the lists are written; past the end when they lack it. */
std::size_t FileIndex(const XmbLists &lists, const std::string &name)
{
    std::size_t index = 0;
    while (index < lists.files.size() && lists.files[index].name != name)
    {
        ++index;
    }
    return index;
}

/** A text with every from replaced by to. */
std::string Replaced(std::string text, const std::string &from, const std::string &to)
{
    for (std::size_t at = text.find(from); at != std::string::npos;
         at = text.find(from, at + to.size()))
    {
        text.replace(at, from.size(), to);
    }
    return text;
}

} // namespace

TEST(XmbVariantsAreAsLongAsTheListsOwnFilesAndAllWritten)
{
    CHECK_EQUAL(std::string("M_TA.XML"), XmbMenuVariant(XmbView{XmbSort::Title, XmbGroup::All}));
    CHECK_EQUAL(std::string("SA_DT.XML"), XmbSavesVariant(kNewestByTitle));
    CHECK_EQUAL(std::string("GA_TT.XML"), XmbGamesVariant(XmbSort::Title));
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    std::vector<std::string> names;
    for (const XmbSort sort : kAllSorts)
    {
        CHECK_EQUAL(std::string(xmbGamesFile).size(), XmbGamesVariant(sort).size());
        names.push_back(XmbGamesVariant(sort));
        for (const XmbGroup group : kAllGroups)
        {
            const XmbView view{sort, group};
            CHECK_EQUAL(std::string(xmbMenuFile).size(), XmbMenuVariant(view).size());
            CHECK_EQUAL(std::string(xmbSavesFile).size(), XmbSavesVariant(view).size());
            names.push_back(XmbMenuVariant(view));
            names.push_back(XmbSavesVariant(view));
            // Each menu opens its own view's saves, which are written before it.
            CHECK(ListFile(lists, XmbMenuVariant(view))
                      .find(XmbSavesVariant(view) + "#csu_saves_view") != std::string::npos);
            CHECK(FileIndex(lists, XmbSavesVariant(view)) < FileIndex(lists, XmbMenuVariant(view)));
            CHECK(FileIndex(lists, XmbGamesVariant(sort)) <
                  FileIndex(lists, XmbSavesVariant(view)));
        }
    }
    for (const XmbSort sort : kAllSorts)
    {
        names.push_back(XmbSelectFile(sort));
    }
    names.insert(names.end(), {xmbMenuFile, xmbSavesFile, xmbGamesFile, xmbRowsFile});
    std::vector<std::string> written;
    for (const XmbFile &file : lists.files)
    {
        written.push_back(file.name);
    }
    std::sort(names.begin(), names.end());
    std::sort(written.begin(), written.end());
    CHECK(names == written);
    CHECK(FileIndex(lists, xmbGamesFile) < FileIndex(lists, xmbSavesFile));
    CHECK(FileIndex(lists, xmbSavesFile) < FileIndex(lists, xmbMenuFile));
    // Each a name the save API takes: 8.3, capitals, digits, '-' and '_'.
    for (const std::string &name : written)
    {
        const std::size_t dot = name.find('.');
        CHECK(dot != std::string::npos && dot <= 8 && name.size() - dot - 1 <= 3);
        CHECK(name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") ==
              std::string::npos);
    }
}

TEST(XmbAllSavesAreListedInOneListInEverySortWithTheSameRows)
{
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    const auto all = [&lists](XmbSort sort)
    { return ListFile(lists, XmbSavesVariant(XmbView{sort, XmbGroup::All})); };
    CHECK_EQUAL(std::string("0,2,1"), SaveKeyOrder(all(XmbSort::DateNewest)));
    // By title whatever its case, then by subtitle.
    CHECK_EQUAL(std::string("1,0,2"), SaveKeyOrder(all(XmbSort::Title)));
    CHECK(all(XmbSort::Title).find("csu_game_") == std::string::npos);
    // A save's row is the same in every view, so its key stays.
    const std::string zeta = RowTable(all(XmbSort::DateNewest), "csu_save_0");
    CHECK(zeta.find("<String>Zeta</String>") != std::string::npos);
    for (const XmbSort sort : kAllSorts)
    {
        CHECK_EQUAL(zeta, RowTable(all(sort), "csu_save_0"));
        CHECK_EQUAL(zeta, RowTable(ListFile(lists, XmbGamesVariant(sort)), "csu_save_0"));
    }
}

TEST(XmbSavesToChooseFromAreListedForAllAndPerGameInEverySort)
{
    std::vector<XmbGame> games = SortableGames();
    games[0].saves[1].icon = "/dev_hdd0/home/00000001/savedata/BLES00001-B/ICON0.PNG";
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    const char selectClass[] = "type:x-xcb/savedata-ps3delegate";
    // Each view is one of the views of its sort's file, all saves' first.
    const auto view = [&lists](XmbSort sort, const std::string &titleId)
    {
        const std::string id = XmbSelectView(sort, titleId);
        const std::string file = ListFile(lists, XmbSelectFile(sort));
        const std::size_t start = file.find("<View id=\"" + id + "\">");
        return start == std::string::npos ? std::string()
                                          : file.substr(start, file.find("</View>", start) - start);
    };
    const std::string file = ListFile(lists, XmbSelectFile(XmbSort::DateNewest));
    CHECK(file.find("<View id=\"csu_select_d\">") <
          file.find("<View id=\"csu_select_d_BLES00001\">"));
    CHECK_EQUAL(std::string("SELECT_D.XML"), XmbSelectFile(XmbSort::DateNewest));
    CHECK_EQUAL(std::string("SELECT_T.XML"), XmbSelectFile(XmbSort::Title));
    CHECK_EQUAL(std::string("csu_select_d"), XmbSelectView(XmbSort::DateNewest));
    CHECK_EQUAL(std::string("csu_select_t_BLES00001"), XmbSelectView(XmbSort::Title, "BLES00001"));
    // The rows come as the XMB's lists have them in the same sort.
    CHECK_EQUAL(std::string("0,2,1"), SaveKeyOrder(view(XmbSort::DateNewest, ""), selectClass));
    CHECK_EQUAL(std::string("1,0,2"), SaveKeyOrder(view(XmbSort::Title, ""), selectClass));
    CHECK_EQUAL(std::string("0,1"),
                SaveKeyOrder(view(XmbSort::DateNewest, "BLES00001"), selectClass));
    CHECK_EQUAL(std::string("1,0"), SaveKeyOrder(view(XmbSort::Title, "BLES00001"), selectClass));
    CHECK_EQUAL(std::string("2"), SaveKeyOrder(view(XmbSort::Title, "BLUS00002"), selectClass));
    // A save with an icon of its own names the folder it is in; one without names a folder that
    // holds no ICON0.PNG, as the user's save does, so the system's image shows.
    const std::string withIcon = RowTable(file, "csu_save_1");
    CHECK(withIcon.find("<Pair key=\"Ps3SaveData:Common.title\"><String>Alpha</String>") !=
          std::string::npos);
    CHECK(withIcon.find("<Pair key=\"Ps3SaveData:Ps3SaveData.subTitle\"><String>Beta</String>") !=
          std::string::npos);
    CHECK(withIcon.find("<Pair key=\"Ps3SaveData:Common.dirPath\">"
                        "<String>/dev_hdd0/home/00000001/savedata</String>") != std::string::npos);
    CHECK(withIcon.find("<Pair key=\"Ps3SaveData:Common.fileName\"><String>BLES00001-B</String>") !=
          std::string::npos);
    CHECK(RowTable(file, "csu_save_0")
              .find("<Pair key=\"Ps3SaveData:Common.dirPath\">"
                    "<String>/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb</String>") !=
          std::string::npos);
    // The XMB's own lists never have the class: there it would open the system's options menu.
    for (const XmbFile &listed : lists.files)
    {
        CHECK(listed.name.rfind("SELECT_", 0) == 0 ||
              listed.content.find(selectClass) == std::string::npos);
    }
    // Signed out there are no saves to choose from.
    const XmbLists signedOut = MakeXmbLists(kSignedOutPlace, false, true, "", {}, kNewestByTitle);
    CHECK(ListFile(signedOut, XmbSelectFile(XmbSort::DateNewest)).find("<Item ") ==
          std::string::npos);
}

TEST(XmbSavesToChooseFromLeaveOutNamesNoSaveFolderCanHave)
{
    std::vector<XmbGame> games = SortableGames();
    // From the cloud a file of any name can come; only a console's save folder name is taken.
    for (const char *odd : {"BLES00001-A&B<C>\"'", "BLES00001-lower",
                            "BLES00001-ABCDEFGHIJKLMNOPQRSTUV", "BLES00001/../X", ""})
    {
        games[0].saves.push_back(
            ListedSave(odd, "Alpha", "Odd", false, "2026-04-01T10:00:00.000Z"));
    }
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    for (const XmbSort sort : kAllSorts)
    {
        const std::string file = ListFile(lists, XmbSelectFile(sort));
        CHECK(file.find("Odd") == std::string::npos);
        CHECK(file.find("<String>BLES00001-A</String>") != std::string::npos);
    }
    // Nor does a game's ID that no save folder name starts with name a view.
    games.push_back(XmbGame{"Odd game", "../SYS", {ListedSave("../SYSTEM", "Odd", "Odd", false)}});
    const XmbLists withOddGame = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    CHECK(ListFile(withOddGame, XmbSelectFile(XmbSort::Title)).find("../SYS") == std::string::npos);
    // The XMB's own lists still show them, as before.
    bool shown = false;
    for (const auto &listed : lists.files)
    {
        shown = shown || (listed.name.rfind("SELECT_", 0) != 0 &&
                          listed.content.find("BLES00001-lower") != std::string::npos);
    }
    CHECK(shown);
}

TEST(XmbSavesToChooseFromOfALargeLibraryAreAFileASort)
{
    std::vector<XmbGame> games;
    for (int g = 0; g < 100; ++g)
    {
        char titleId[16];
        std::snprintf(titleId, sizeof titleId, "BLES%05d", g);
        XmbGame game{std::string("Game ") + titleId, titleId, {}};
        for (int s = 0; s < 20; ++s)
        {
            char name[32];
            std::snprintf(name, sizeof name, "%s-SLOT%02d", titleId, s);
            game.saves.push_back(ListedSave(name, game.title, std::string("Slot ") + name, false,
                                            "2026-04-01T10:00:00.000Z"));
        }
        games.push_back(game);
    }
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    const std::string file = ListFile(lists, XmbSelectFile(XmbSort::DateNewest));
    // 2000 saves, in the view of all and once more in their games' views: the plugin reads the
    // file a line at a time, and only the lines of the view it shows.
    std::size_t rows = 0;
    for (std::size_t at = file.find("<Item "); at != std::string::npos;
         at = file.find("<Item ", at + 1))
    {
        ++rows;
    }
    CHECK_EQUAL(std::size_t(4000), rows);
    CHECK(file.size() < 2 * 1024 * 1024);
    // A game's view holds that game's saves only.
    const std::string titled = ListFile(lists, XmbSelectFile(XmbSort::Title));
    const std::size_t start = titled.find("<View id=\"csu_select_t_BLES00042\">");
    const std::string one = titled.substr(start, titled.find("</View>", start) - start);
    CHECK(one.find("BLES00042-SLOT19") != std::string::npos);
    CHECK(one.find("BLES00041-") == std::string::npos && one.size() < 16 * 1024);
}

TEST(XmbFilesOfOlderListsAreStaleAndNoOthers)
{
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    std::vector<std::string> present{"SELECT_O.XML"};
    // The views of the sorts the lists offered before: oldest first and by size.
    for (const char *old :
         {"M_OT.XML", "M_SA.XML", "SA_OA.XML", "SA_ST.XML", "GA_OT.XML", "GA_ST.XML"})
    {
        present.push_back(old);
    }
    // Every file of these lists stays, and so does anything not of the lists' naming: the user's
    // sign-in and sync state among them, in the user's save.
    for (const XmbFile &file : lists.files)
    {
        present.push_back(file.name);
    }
    for (const char *other : {"M_OT.TXT", "M_", "MINE.XML", "SAVES.BAK", "NOTES.XML", "CONFIG.DAT",
                              "STATE.DAT", "ICON0.PNG", "PARAM.SFO"})
    {
        present.push_back(other);
    }
    CHECK(StaleXmbFiles(present, lists) ==
          (std::vector<std::string>{"SELECT_O.XML", "M_OT.XML", "M_SA.XML", "SA_OA.XML",
                                    "SA_ST.XML", "GA_OT.XML", "GA_ST.XML"}));
}

TEST(XmbGamesAreFoldersByTitleWithTheirSavesInEverySort)
{
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    const std::string byTitle =
        ListFile(lists, XmbSavesVariant(XmbView{XmbSort::Title, XmbGroup::ByTitle}));
    CHECK(SaveKeyOrder(byTitle).empty());
    CHECK(byTitle.find("GA_TT.XML#csu_game_0_view") != std::string::npos);
    CHECK(byTitle.find("GA_TT.XML#csu_game_1_view") != std::string::npos);
    CHECK(byTitle.find("<String>Alpha</String>") < byTitle.find("<String>beta</String>"));
    // Within a game the saves go by the sort; its saves share the title, so they go by subtitle.
    const auto alpha = [&lists](XmbSort sort)
    {
        const std::string file = ListFile(lists, XmbGamesVariant(sort));
        return SaveKeyOrder(file.substr(0, file.find("csu_game_1_view")));
    };
    CHECK_EQUAL(std::string("0,1"), alpha(XmbSort::DateNewest));
    CHECK_EQUAL(std::string("1,0"), alpha(XmbSort::Title));
    CHECK_EQUAL(std::string("1,0,2"),
                SaveKeyOrder(ListFile(lists, XmbGamesVariant(XmbSort::Title))));
}

TEST(XmbListsOwnFilesHoldTheChosenViewAndOpenEachOther)
{
    const XmbView all{XmbSort::Title, XmbGroup::All};
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), all);
    CHECK_EQUAL(Replaced(ListFile(lists, XmbMenuVariant(all)), XmbSavesVariant(all), xmbSavesFile),
                ListFile(lists, xmbMenuFile));
    CHECK_EQUAL(ListFile(lists, XmbSavesVariant(all)), ListFile(lists, xmbSavesFile));
    CHECK_EQUAL(ListFile(lists, XmbGamesVariant(XmbSort::Title)), ListFile(lists, xmbGamesFile));
    const XmbView grouped{XmbSort::Title, XmbGroup::ByTitle};
    const XmbLists other = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), grouped);
    CHECK_EQUAL(Replaced(ListFile(other, XmbSavesVariant(grouped)), XmbGamesVariant(XmbSort::Title),
                         xmbGamesFile),
                ListFile(other, xmbSavesFile));
    CHECK_EQUAL(ListFile(other, XmbGamesVariant(XmbSort::Title)), ListFile(other, xmbGamesFile));
    CHECK(XmbFolderFile(kXmbPlace, CSU_CURRENT_DIR).find(std::string(xmbMenuFile) + "#") !=
          std::string::npos);
}

TEST(XmbRowsIndexTellsTheTextsOfEachRow)
{
    XmbSave save = ListedSave("BLES00001-SAVE", "Tab\tGame", "Sub\\way", true);
    save.info = "1/1/2026  10:00  64 KB";
    save.updated = "1/1/2026  10:00";
    save.size = "64 KB";
    save.detail = "Line 1\nLine 2";
    const XmbLists lists =
        MakeXmbLists(kXmbPlace, true, true, "11.8 GB / 15 GB",
                     {XmbGame{"Tab\tGame", "BLES00001", {save}}}, kNewestByTitle);
    // A backslash, a tab and a line break in a field are escaped; tabs separate the fields. The
    // saves in the cloud's row comes first, with no title: the system names it.
    CHECK_EQUAL(std::string("C\tcsu_cloud\t\t\t11.8 GB / 15 GB\n"
                            "G\tcsu_game_0\tBLES00001\tTab\\tGame\tBLES00001 | 1 save\t1\n"
                            "S\tcsu_save_0\tBLES00001-SAVE\tTab\\tGame\t"
                            "1/1/2026  10:00  64 KB\tSub\\\\way\t1/1/2026  10:00\t"
                            "64 KB\tLine 1\\nLine 2\tBLES00001\titem_tex_ps3util\n"),
                ListFile(lists, xmbRowsFile));
}

TEST(XmbRowsIndexTellsTheIconEachSaveRowShows)
{
    const std::string file = "/dev_hdd0/home/00000001/savedata/BLES00001-OWN/ICON0.PNG";
    XmbSave own = ListedSave("BLES00001-OWN", "Game", "Own", true);
    own.icon = file;
    const XmbLists lists =
        MakeXmbLists(kXmbPlace, true, true, "",
                     {XmbGame{"Game",
                              "BLES00001",
                              {own, ListedSave("BLES00001-HAS", "Game", "Has", true),
                               ListedSave("BLES00001-ONLY", "Game", "Only", false)}}},
                     kNewestByTitle);
    // Each save's last field is what its row shows: its own icon's file, else the system's icon.
    const std::string index = ListFile(lists, xmbRowsFile);
    const auto record = [&index](const std::string &name)
    {
        const std::size_t at = index.find("\t" + name + "\t");
        return at != std::string::npos ? index.substr(at, index.find('\n', at) - at) : "";
    };
    CHECK(record("BLES00001-OWN").ends_with("\t" + file));
    CHECK(record("BLES00001-HAS").ends_with("\titem_tex_ps3util"));
    CHECK(record("BLES00001-ONLY").ends_with("\ttex_album_icon"));
    const std::string games = ListFile(lists, xmbGamesFile);
    CHECK(games.find("<Pair key=\"icon\"><String>" + file + "</String>") != std::string::npos);
    CHECK(games.find("<Pair key=\"icon_rsc\"><String>item_tex_ps3util</String>") !=
          std::string::npos);
    CHECK(games.find("<Pair key=\"icon_rsc\"><String>tex_album_icon</String>") !=
          std::string::npos);
}

TEST(XmbLocalStorageIsTheSystemsSavedDataUtilityUnderItsOwnTitle)
{
    // category_game.xml's Table sdps3 (4.82 and 4.88), but its title_rsc, as the flash has it: the
    // '&' in the queries unescaped.
    const std::string systemPairs =
        "\t\t\t\t<Pair key=\"icon_rsc\"><String>item_tex_ps3util</String></Pair>\n"
        "\t\t\t\t<Pair key=\"icon_notation\"><String>WNT_XmbItemSavePS3</String></Pair>\n"
        "\t\t\t\t<Pair key=\"action\"><String>exec_ps3savedata</String></Pair>\n"
        "\t\t\t\t<Pair key=\"ms_connection\"><String>xcb://localhost/query?table=MMS_MEDIA_TYPE_"
        "SYSTEM&subclass=x-xcb/storagemedia-sdps3&sort=+StorageMedia:StorageMedia.sortOrder&genre="
        "Game&cond=Ae+StorageMedia:StorageMedia.stat.mediaStatus "
        "%xCB_MEDIA_INSERTED+Ae+StorageMedia"
        ":StorageMedia.deviceType %xCB_DEVICE_TYPE_MS+AGL+StorageMedia:StorageMedia.type "
        "%xCB_MEDIA_"
        "TYPE_MS_STD %xCB_MEDIA_TYPE_MS_IOX+Ae+StorageMedia:StorageMedia.mediaFormat %xCB_MEDIA_"
        "FORMAT_DATA</String></Pair>\n"
        "\t\t\t\t<Pair key=\"sd_connection\"><String>xcb://localhost/query?table=MMS_MEDIA_TYPE_"
        "SYSTEM&subclass=x-xcb/storagemedia-sdps3&sort=+StorageMedia:StorageMedia.sortOrder&genre="
        "Game&cond=Ae+StorageMedia:StorageMedia.stat.mediaStatus "
        "%xCB_MEDIA_INSERTED+Ae+StorageMedia"
        ":StorageMedia.deviceType %xCB_DEVICE_TYPE_SD+Ae+StorageMedia:StorageMedia.mediaFormat "
        "%xCB_MEDIA_FORMAT_DATA</String></Pair>\n"
        "\t\t\t\t<Pair key=\"cf_connection\"><String>xcb://localhost/query?table=MMS_MEDIA_TYPE_"
        "SYSTEM&subclass=x-xcb/storagemedia-sdps3&sort=+StorageMedia:StorageMedia.sortOrder&genre="
        "Game&cond=Ae+StorageMedia:StorageMedia.stat.mediaStatus "
        "%xCB_MEDIA_INSERTED+Ae+StorageMedia"
        ":StorageMedia.deviceType %xCB_DEVICE_TYPE_CF+Ae+StorageMedia:StorageMedia.mediaFormat "
        "%xCB_MEDIA_FORMAT_DATA</String></Pair>\n"
        "\t\t\t\t<Pair key=\"mass_connection\"><String>xcb://localhost/query?table=MMS_MEDIA_TYPE_"
        "SYSTEM&subclass=x-xcb/storagemedia-sdps3&sort=+StorageMedia:StorageMedia.sortOrder+"
        "StorageMedia:StorageMedia.timeInserted&genre=Game&cond=Ae+StorageMedia:StorageMedia.stat."
        "mediaStatus %xCB_MEDIA_INSERTED+AGL+StorageMedia:StorageMedia.deviceType %xCB_DEVICE_TYPE_"
        "USBMASS %xCB_DEVICE_TYPE_USBWM+An+StorageMedia:StorageMedia.deviceType %xCB_DEVICE_TYPE_"
        "ETHER+Ae+StorageMedia:StorageMedia.mediaFormat %xCB_MEDIA_FORMAT_DATA</String></Pair>\n"
        "\t\t\t\t<Pair key=\"data_connection\"><String>xcb://localhost/query?limit=2048&ssort=root."
        "sort_selected.savedata_ps3_all</String></Pair>\n";
    const std::string menu =
        ListFile(MakeXmbLists(kXmbPlace, true, false, "", {}, kNewestByTitle), xmbMenuFile);
    CHECK(menu.find("\t\t\t<Table key=\"csu_local\">\n"
                    "\t\t\t\t<Pair key=\"title\"><String>Local Storage</String></Pair>\n" +
                    systemPairs + "\t\t\t</Table>\n") != std::string::npos);
    // When the rows cannot run too, as it runs no script; signed out it is not listed.
    CHECK(menu.find("key=\"csu_local\" attr=\"csu_local\"/>") != std::string::npos);
    const std::string signedOut =
        ListFile(MakeXmbLists(kSignedOutPlace, false, true, "", {}, kNewestByTitle), xmbMenuFile);
    CHECK(signedOut.find("csu_local") == std::string::npos);
}

TEST(XmbSaveCarriesItsDetailWithoutTheLineBreaksAfterIt)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/PARAM.SFO",
                      MakeSfo(SaveTexts{"Game One", "Chapter 3", "Level 12\nBoss\n\n"},
                              TestOwner(1, 'a', "0123456789abcdef")),
                      kWritten);
    setup.Run();
    Browsing here(setup, setup.console);
    const std::vector<XmbGame> games = XmbGames(here.browser, setup.console, kSavedata, kXmbDates);
    CHECK(games.size() == 2 && games[1].saves.size() == 1 &&
          games[1].saves[0].subtitle == "Chapter 3" &&
          games[1].saves[0].detail == "Level 12\nBoss");
}
