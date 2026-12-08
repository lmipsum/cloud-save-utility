// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/XmbLists.h"

#include "app/SavedDataUtilityRow.h"
#include "app/XmbCategory.h"

#include "sync/GameName.h"

#include "cloud_storage_name.h"
#include "csu_paths.h"
#include "save_folder_name.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <iterator>
#include <sstream>

namespace
{
// The view of a list file that the XMB opens.
const char kMenuView[] = "csu_menu_view";
const char kSavesView[] = "csu_saves_view";
const char kCloudKey[] = "csu_cloud";
// The folder of the console's own saves, the system's Saved Data Utility.
const char kLocalKey[] = "csu_local";
const char kGameKeyPrefix[] = "csu_game_";
const char kGameViewSuffix[] = "_view";
const char kSaveKeyPrefix[] = "csu_save_";
// The folder is named like the system's Saved Data Utility, beside which it is.
const char kFolderTitle[] = "Cloud Save Utility";
// The system's own texts, by their names in the Game column's resources, which the XMB shows in the
// system's language.
const char kSyncRsc[] = "msg_sync_with_server";
const char kSignInRsc[] = "msg_signin";
const char kSignOutRsc[] = "msg_signout";
// The folder of the console's own saves; the user's own name for it.
const char kLocalTitle[] = "Local Storage";
// The sync row's description; no text of the system's tells it.
const char kSyncInfo[] = "Syncs your saved data with Google Drive.";
// The row that takes the app's part of the system off the console, before the user deletes the app.
const char kUninstallTitle[] = "Uninstall Cloud Save Utility";
const char kUninstallInfo[] = "Removes Cloud Save Utility's XMB entries and helper from this PS3.";
// The system's icons, by their names in explore_plugin's resources (explore_plugin_full.rco), where
// the XMB looks an icon_rsc up; a name not there shows no icon (measured on RPCS3). Only names a
// stock firmware has: a custom firmware adds its own. The rows' own; a downloaded save without an
// icon of its own, which a game's folder none of whose listed saves has one shares; and a save
// only in the cloud, which the row that asks for webMAN shares. The app's folder and its Cloud
// Storage row show the app's own pictures (XmbPlace::folderIcon, XmbPlace::cloudIcon).
const char kSyncIcon[] = "tex_loading_icon";
const char kAccountIcon[] = "tex_Avatar_Default";
const char kUninstallIcon[] = "item_tex_cam_icon";
const char kDownloadedIcon[] = "item_tex_ps3util";
const char kInCloudIcon[] = "tex_album_icon";
// The icon file of a save folder.
const char kSaveIcon[] = "ICON0.PNG";
// The longest title, sub-title and detail a PARAM.SFO holds. A text from the cloud may be
// anything: the lists keep at most these, and the rows' index also cuts a save's name, its date,
// size and description to the sizes below, so that each of its lines, and each line of the
// selection lists, fits what the plugin reads as one (plugin/common/file_lines.h: 4095 bytes), even
// with every character escaped to two. A row's title and description are cut alike in the XMB's
// lists and in the index, by which the plugin finds the row.
const std::size_t kTitleMaxBytes = 128;
const std::size_t kSubtitleMaxBytes = 128;
const std::size_t kDetailMaxBytes = 1024;
// A name, a key or a game's ID: a save folder's name has 31 bytes at most, and an ID 9.
const std::size_t kNameMaxBytes = 64;
// A date or a size as shown, and the description of a row: a sub-title, a date and a size.
const std::size_t kShownMaxBytes = 64;
const std::size_t kInfoMaxBytes = 320;

// Every view; a view's letters, as the launcher plugin writes them, are at its sort's and group's
// place in these.
const XmbSort kSorts[] = {XmbSort::DateNewest, XmbSort::Title};
const XmbGroup kGroups[] = {XmbGroup::ByTitle, XmbGroup::All};
const char kSortLetters[] = "dt";
const char kGroupLetters[] = "ta";
const XmbView kDefaultView{XmbSort::DateNewest, XmbGroup::ByTitle};
// The Saved Data Utility's row class and the keys it reads: the title, the subtitle, and the
// folder and the save folder's name it loads the save's ICON0.PNG from.
const char kSelectClass[] = "type:x-xcb/savedata-ps3delegate";
const char kSelectTitle[] = "Ps3SaveData:Common.title";
const char kSelectSubtitle[] = "Ps3SaveData:Ps3SaveData.subTitle";
const char kSelectDirectory[] = "Ps3SaveData:Common.dirPath";
const char kSelectName[] = "Ps3SaveData:Common.fileName";
// The rows' index: what tells a game's row from a save's, and what separates the fields.
const char kGameRecord[] = "G";
const char kCloudRecord[] = "C";
const char kSaveRecord[] = "S";
const char kFieldSeparator = '\t';

/** A count in digits; the console's C++ library offers no std::to_string. */
std::string Digits(std::size_t count)
{
    std::ostringstream text;
    text << count;
    return text.str();
}

char SortLetter(XmbSort sort)
{
    return kSortLetters[static_cast<std::size_t>(sort)];
}

char GroupLetter(XmbGroup group)
{
    return kGroupLetters[static_cast<std::size_t>(group)];
}

/**
 * A variant's name: its stem, the view's letters and the suffix, which make it as long as the file
 * of the lists' own name.
 */
std::string VariantName(const char *stem, XmbSort sort, XmbGroup group)
{
    return stem + std::string(1, SortLetter(sort)) + GroupLetter(group) + CSU_LIST_SUFFIX;
}

/** A text as an XML attribute or element holds it. */
std::string Escaped(const std::string &text)
{
    std::string escaped;
    for (const char c : text)
    {
        switch (c)
        {
        case '&':
            escaped += "&amp;";
            break;
        case '<':
            escaped += "&lt;";
            break;
        case '>':
            escaped += "&gt;";
            break;
        case '"':
            escaped += "&quot;";
            break;
        default:
            escaped += c;
        }
    }
    return escaped;
}

/** A game folder's description: its ID and how many saves it has. */
std::string GameInfo(const XmbGame &game)
{
    return game.titleId + " | " + SaveCount(game.saves.size());
}

/** A pair of an attribute table. */
std::string Pair(const char *key, const std::string &value)
{
    return std::string("\t\t\t\t<Pair key=\"") + key + "\"><String>" + Escaped(value) +
           "</String></Pair>\n";
}

/** An icon's pair: the file when there is one, the system's icon otherwise. */
std::string IconPair(const std::string &file, const char *systemIcon)
{
    return file.empty() ? Pair("icon_rsc", systemIcon) : Pair("icon", file);
}

/** Where the XMB reads a view of a list file. */
std::string ViewSource(const XmbPlace &place, const std::string &file, const std::string &view)
{
    return "xmb://localhost" + place.directory + file + "#" + view;
}

/** The pairs that make a row run its webMAN script, through webMAN's proxy. */
std::string ActionPairs(const XmbPlace &place, const std::string &key)
{
    return Pair("module_name", "idle_plugin") + Pair("bar_action", "none") +
           Pair("module_action", "/play.ps3" + place.scriptDirectory + key + xmbScriptSuffix);
}

/** A row's attribute table. */
std::string Table(const std::string &key, const std::string &pairs)
{
    return "\t\t\t<Table key=\"" + key + "\">\n" + pairs + "\t\t\t</Table>\n";
}

/** A row of the XMB's action class; it starts what its pairs name, nothing without them. */
std::string ActionItem(const std::string &key)
{
    return "\t\t\t<Item class=\"type:x-xmb/module-action\" key=\"" + key + "\" attr=\"" + key +
           "\"/>\n";
}

/** A row that opens a folder. */
std::string FolderItem(const std::string &key, const std::string &source)
{
    return "\t\t\t<Query class=\"type:x-xmb/folder-pixmap\" key=\"" + key + "\" attr=\"" + key +
           "\" src=\"" + Escaped(source) + "\"/>\n";
}

/** A view with its tables and rows. */
std::string View(const std::string &id, const std::string &tables, const std::string &items)
{
    return "\t<View id=\"" + id + "\">\n\t\t<Attributes>\n" + tables +
           "\t\t</Attributes>\n\t\t<Items>\n" + items + "\t\t</Items>\n\t</View>\n";
}

/** A list file of views. */
std::string Document(const std::string &views)
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<XMBML version=\"1.0\">\n" + views +
           "</XMBML>\n";
}

/**
 * The menu's rows but the folder of the saves in the cloud, which opens another file in each view.
 * The folder comes after the row that asks for webMAN, then the folder of the console's own saves,
 * then the rows that act.
 */
struct MenuRows
{
    std::string tables;
    std::string leadingItems;
    bool cloud;
    std::string localItem;
    std::string actionItems;
};

/**
 * The menu's rows.
 * @param scripts receives the scripts of the rows that act
 */
MenuRows MakeMenuRows(const XmbPlace &place, bool signedIn, bool webman,
                      const std::string &freeSpace, std::vector<XmbScript> &scripts)
{
    MenuRows rows{std::string(), std::string(), signedIn, std::string(), std::string()};
    // A row's title is a system text, but the uninstall row's; its description, when it has one, is
    // the app's own.
    const auto addAction = [&](const char *key, const char *icon, const std::string &titlePair,
                               const char *info, const char *action)
    {
        if (!webman)
        {
            return;
        }
        const std::string described = info != nullptr ? Pair("info", info) : std::string();
        rows.tables +=
            Table(key, Pair("icon_rsc", icon) + titlePair + described + ActionPairs(place, key));
        rows.actionItems += ActionItem(key);
        scripts.push_back(XmbScript{key, action});
    };
    if (!webman)
    {
        rows.tables += Table(
            "csu_webman", Pair("icon_rsc", kInCloudIcon) + Pair("title", "Install webMAN MOD") +
                              Pair("info", "The rows here need it to start Cloud Save Utility."));
        rows.leadingItems += ActionItem("csu_webman");
    }
    // Last, signed in or not, as nothing of the cloud is needed to take the app off the console.
    const auto addUninstall = [&]()
    {
        addAction("csu_uninstall", kUninstallIcon, Pair("title", kUninstallTitle), kUninstallInfo,
                  xmbUninstall);
    };
    if (!signedIn)
    {
        addAction("csu_signin", kAccountIcon, Pair("title_rsc", kSignInRsc), nullptr, xmbSignIn);
        addUninstall();
        return rows;
    }
    const std::string free = freeSpace.empty() ? std::string() : Pair("info", freeSpace);
    rows.tables +=
        Table(kCloudKey, Pair("icon", place.cloudIcon) + Pair("title", CLOUD_STORAGE_NAME) + free);
    // The system's own Saved Data Utility, under the user's name for it: the launcher plugin's hook
    // gives its save rows' Options menu the app's copies to the cloud (plugin/launcher sdu_hook.h).
    rows.tables += Table(kLocalKey, Pair("title", kLocalTitle) + SavedDataUtilityPairs());
    rows.localItem = SavedDataUtilityItem(kLocalKey);
    addAction("csu_sync", kSyncIcon, Pair("title_rsc", kSyncRsc), kSyncInfo, xmbSync);
    addAction("csu_signout", kAccountIcon, Pair("title_rsc", kSignOutRsc), nullptr, xmbSignOut);
    addUninstall();
    return rows;
}

/** The menu's file, whose folder of the saves in the cloud opens a file of them. */
std::string MenuDocument(const XmbPlace &place, const MenuRows &rows, const std::string &savesFile)
{
    const std::string cloud = rows.cloud
                                  ? FolderItem(kCloudKey, ViewSource(place, savesFile, kSavesView))
                                  : std::string();
    return Document(View(kMenuView, rows.tables,
                         rows.leadingItems + cloud + rows.localItem + rows.actionItems));
}

/** A save's row, and the key it has in every view. */
struct SaveRow
{
    const XmbSave *save;
    std::string key;
};

/** A game's folder row, and its saves' rows, newest first. */
struct GameRow
{
    const XmbGame *game;
    std::string key;
    std::vector<SaveRow> saves;
};

/**
 * Keys every row once, the saves' running on from game to game, as a view lists them all in one
 * list: in the order the games come, by title, and their saves, newest first.
 */
std::vector<GameRow> KeyRows(const std::vector<XmbGame> &games)
{
    std::vector<GameRow> rows;
    std::size_t saveNumber = 0;
    for (std::size_t g = 0; g < games.size(); ++g)
    {
        GameRow game{&games[g], kGameKeyPrefix + Digits(g), std::vector<SaveRow>()};
        for (const XmbSave &save : games[g].saves)
        {
            game.saves.push_back(SaveRow{&save, kSaveKeyPrefix + Digits(saveNumber++)});
        }
        rows.push_back(game);
    }
    return rows;
}

/** Whether text a comes before text b, and on a tie text c before text d, from A to Z. */
bool LessByTwo(const std::string &a, const std::string &b, const std::string &c,
               const std::string &d)
{
    return LessIgnoringCase(a, b) || (!LessIgnoringCase(b, a) && LessIgnoringCase(c, d));
}

/** Whether save a comes before save b in a sort. */
bool Before(const XmbSave &a, const XmbSave &b, XmbSort sort)
{
    // RFC 3339 times in one form sort as text does.
    switch (sort)
    {
    case XmbSort::DateNewest:
        return a.modified > b.modified;
    case XmbSort::Title:
        return LessByTwo(a.title, b.title, a.subtitle, b.subtitle);
    }
    return false;
}

/** Saves' rows in a sort; those that sort alike keep their order, as their keys go. */
std::vector<SaveRow> Sorted(std::vector<SaveRow> rows, XmbSort sort)
{
    std::stable_sort(rows.begin(), rows.end(), [sort](const SaveRow &a, const SaveRow &b)
                     { return Before(*a.save, *b.save, sort); });
    return rows;
}

/** A view of saves' rows, which start nothing: a save's options menu acts on it. */
std::string SavesView(const std::string &id, const std::vector<SaveRow> &rows)
{
    std::string tables;
    std::string items;
    for (const SaveRow &row : rows)
    {
        const XmbSave &save = *row.save;
        tables +=
            Table(row.key, IconPair(save.icon, save.downloaded ? kDownloadedIcon : kInCloudIcon) +
                               Pair("title", CutText(save.title, kTitleMaxBytes)) +
                               Pair("info", CutText(save.info, kInfoMaxBytes)));
        items += ActionItem(row.key);
    }
    return View(id, tables, items);
}

/** The file of each game's saves, a view each, in a sort. */
std::string GamesDocument(const std::vector<GameRow> &games, XmbSort sort)
{
    std::string views;
    for (const GameRow &game : games)
    {
        views += SavesView(game.key + kGameViewSuffix, Sorted(game.saves, sort));
    }
    return Document(views);
}

/** The icon of a game's folder: the first of its saves' own icons; empty when none has one. */
std::string FolderIcon(const std::vector<SaveRow> &saves)
{
    for (const SaveRow &save : saves)
    {
        if (!save.save->icon.empty())
        {
            return save.save->icon;
        }
    }
    return std::string();
}

/**
 * The file of the saves in the cloud in a view: a folder per game by title, which opens the game's
 * view in a file of each game's saves, or all saves in one list.
 */
std::string SavesDocument(const XmbPlace &place, const std::vector<GameRow> &games,
                          const XmbView &view, const std::string &gamesFile)
{
    if (view.group == XmbGroup::All)
    {
        std::vector<SaveRow> all;
        for (const GameRow &game : games)
        {
            all.insert(all.end(), game.saves.begin(), game.saves.end());
        }
        return Document(SavesView(kSavesView, Sorted(all, view.sort)));
    }
    std::string tables;
    std::string items;
    // A game's folder shows the icon of the first of its saves it lists that has one, as the Saved
    // Data Utility's folder of a game's saves shows a save's icon (the launcher frames it).
    for (const GameRow &game : games)
    {
        tables +=
            Table(game.key, IconPair(FolderIcon(Sorted(game.saves, view.sort)), kDownloadedIcon) +
                                Pair("title", CutText(game.game->title, kTitleMaxBytes)) +
                                Pair("info", CutText(GameInfo(*game.game), kInfoMaxBytes)));
        items += FolderItem(game.key, ViewSource(place, gamesFile, game.key + kGameViewSuffix));
    }
    return Document(View(kSavesView, tables, items));
}

/**
 * The folder the selection's row loads the save's icon from. A save that shows no icon of its own
 * names the lists' folder, which holds no save, so the row shows the system's image; the icon of a
 * save only in the cloud is never fetched for it.
 */
std::string SelectIconDirectory(const XmbPlace &place, const XmbSave &save)
{
    const std::string inSaveFolder = "/" + save.name + "/" + kSaveIcon;
    if (save.icon.size() > inSaveFolder.size() &&
        save.icon.compare(save.icon.size() - inSaveFolder.size(), inSaveFolder.size(),
                          inSaveFolder) == 0)
    {
        return save.icon.substr(0, save.icon.size() - inSaveFolder.size());
    }
    return WithoutTrailingSlash(place.directory);
}

/**
 * A view of saves to choose several from, as the Saved Data Utility's rows. A save whose name is
 * not one a save folder can have is left out: the plugin and the app take no such name for a copy
 * or a delete.
 */
std::string SelectView(const XmbPlace &place, const std::string &id,
                       const std::vector<SaveRow> &rows)
{
    std::string tables;
    std::string items;
    for (const SaveRow &row : rows)
    {
        const XmbSave &save = *row.save;
        if (!save_folder_name_valid(save.name.data(), save.name.size()))
        {
            continue;
        }
        tables +=
            Table(row.key, Pair(kSelectTitle, CutText(save.title, kTitleMaxBytes)) +
                               Pair(kSelectSubtitle, CutText(save.subtitle, kSubtitleMaxBytes)) +
                               Pair(kSelectDirectory, SelectIconDirectory(place, save)) +
                               Pair(kSelectName, save.name));
        items += std::string("\t\t\t<Item class=\"") + kSelectClass + "\" key=\"" + row.key +
                 "\" attr=\"" + row.key + "\"/>\n";
    }
    return View(id, tables, items);
}

/**
 * The files of the saves to choose several from, a view each: all saves, and each game's, in
 * every sort. A file per view, so that the plugin reads only the one it shows.
 */
void AddSelectFiles(const XmbPlace &place, const std::vector<GameRow> &games,
                    const std::function<void(const std::string &, const std::string &)> &add)
{
    std::vector<SaveRow> all;
    for (const GameRow &game : games)
    {
        all.insert(all.end(), game.saves.begin(), game.saves.end());
    }
    for (const XmbSort sort : kSorts)
    {
        const std::string view = XmbSelectView(sort);
        add(view + CSU_LIST_SUFFIX, Document(SelectView(place, view, Sorted(all, sort))));
        for (const GameRow &game : games)
        {
            // The game's ID names a file; one no save folder name could start with names none.
            const std::string &titleId = game.game->titleId;
            if (!save_folder_name_valid(titleId.data(), titleId.size()))
            {
                continue;
            }
            const std::string gameView = XmbSelectView(sort, titleId);
            add(gameView + CSU_LIST_SUFFIX,
                Document(SelectView(place, gameView, Sorted(game.saves, sort))));
        }
    }
}

/** A field of the rows' index, whose tabs and line breaks would end the field or the row. */
std::string IndexField(const std::string &text)
{
    std::string field;
    for (const char c : text)
    {
        switch (c)
        {
        case '\\':
            field += "\\\\";
            break;
        case '\t':
            field += "\\t";
            break;
        case '\n':
            field += "\\n";
            break;
        default:
            field += c;
        }
    }
    return field;
}

/** A field of a row of the rows' index, and the most bytes it keeps. */
struct IndexText
{
    const std::string &text;
    std::size_t maxBytes;
};

/** A row of the rows' index. */
std::string IndexLine(const std::vector<IndexText> &fields)
{
    std::string line;
    for (std::size_t f = 0; f < fields.size(); ++f)
    {
        if (f > 0)
        {
            line += kFieldSeparator;
        }
        line += IndexField(CutText(fields[f].text, fields[f].maxBytes));
    }
    return line + "\n";
}

/** The saves in the cloud's own row, which the plugin finds by its key alone: no title is kept. */
std::string CloudIndexLine(const std::string &freeSpace)
{
    const std::string cloudKind = kCloudRecord;
    return IndexLine({{cloudKind, kNameMaxBytes},
                      {kCloudKey, kNameMaxBytes},
                      {std::string(), kNameMaxBytes},
                      {std::string(), kTitleMaxBytes},
                      {freeSpace, kInfoMaxBytes}});
}

/** The rows' index of the games and their saves, as xmbRowsFile tells it. */
std::string RowsIndex(const std::vector<GameRow> &games)
{
    std::string index;
    for (const GameRow &game : games)
    {
        const XmbGame &listed = *game.game;
        const std::string gameKind = kGameRecord;
        const std::string info = GameInfo(listed);
        const std::string count = Digits(listed.saves.size());
        index += IndexLine({{gameKind, kNameMaxBytes},
                            {game.key, kNameMaxBytes},
                            {listed.titleId, kNameMaxBytes},
                            {listed.title, kTitleMaxBytes},
                            {info, kInfoMaxBytes},
                            {count, kNameMaxBytes}});
        for (const SaveRow &row : game.saves)
        {
            const XmbSave &save = *row.save;
            const std::string saveKind = kSaveRecord;
            index += IndexLine({{saveKind, kNameMaxBytes},
                                {row.key, kNameMaxBytes},
                                {save.name, kNameMaxBytes},
                                {save.title, kTitleMaxBytes},
                                {save.info, kInfoMaxBytes},
                                {save.subtitle, kSubtitleMaxBytes},
                                {save.updated, kShownMaxBytes},
                                {save.size, kShownMaxBytes},
                                {save.detail, kDetailMaxBytes},
                                {save.titleId, kNameMaxBytes}});
        }
    }
    return index;
}

} // namespace

XmbView ParseXmbView(const std::string &text)
{
    std::string letters = text;
    while (!letters.empty() && (letters.back() == '\n' || letters.back() == '\r'))
    {
        letters.pop_back();
    }
    if (letters.size() != 2)
    {
        return kDefaultView;
    }
    XmbView view = kDefaultView;
    for (const XmbSort sort : kSorts)
    {
        if (SortLetter(sort) == letters[0])
        {
            view.sort = sort;
        }
    }
    for (const XmbGroup group : kGroups)
    {
        if (GroupLetter(group) == letters[1])
        {
            view.group = group;
        }
    }
    return view;
}

std::string XmbMenuVariant(const XmbView &view)
{
    return VariantName(CSU_MENU_LIST_STEM, view.sort, view.group);
}

std::string XmbSavesVariant(const XmbView &view)
{
    return VariantName(CSU_SAVES_LIST_STEM, view.sort, view.group);
}

std::string XmbGamesVariant(XmbSort sort)
{
    return VariantName(CSU_GAMES_LIST_STEM, sort, XmbGroup::ByTitle);
}

std::vector<std::string> StaleXmbFiles(const std::vector<std::string> &present,
                                       const XmbLists &lists)
{
    // The names the lists make in a view's or a game's turn; the rest are the same in every lists.
    const char *const stems[] = {CSU_MENU_LIST_STEM, CSU_SAVES_LIST_STEM, CSU_GAMES_LIST_STEM,
                                 CSU_SELECT_VIEW_STEM};
    const std::string suffix(CSU_LIST_SUFFIX);
    std::vector<std::string> stale;
    for (const std::string &name : present)
    {
        const bool listFile = name.size() > suffix.size() &&
                              name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
        const bool ours = std::any_of(std::begin(stems), std::end(stems), [&name](const char *stem)
                                      { return name.compare(0, std::strlen(stem), stem) == 0; });
        const bool current =
            std::any_of(lists.files.begin(), lists.files.end(),
                        [&name](const XmbFile &file) { return file.name == name; });
        if (listFile && ours && !current)
        {
            stale.push_back(name);
        }
    }
    return stale;
}

std::vector<std::string> AppXmbFiles(const std::vector<std::string> &present)
{
    // Every file of the lists' naming is stale to lists that have none.
    std::vector<std::string> own = StaleXmbFiles(present, XmbLists());
    const char *const fixed[] = {xmbFolderFile, xmbMenuFile, xmbSavesFile, xmbGamesFile,
                                 xmbRowsFile};
    for (const std::string &name : present)
    {
        if (std::any_of(std::begin(fixed), std::end(fixed),
                        [&name](const char *file) { return name == file; }))
        {
            own.push_back(name);
        }
    }
    return own;
}

std::string XmbSelectView(XmbSort sort, const std::string &titleId)
{
    const std::string all = CSU_SELECT_VIEW_STEM + std::string(1, SortLetter(sort));
    return titleId.empty() ? all : all + CSU_SELECT_GAME_SEPARATOR + titleId;
}

XmbLists MakeXmbLists(const XmbPlace &place, bool signedIn, bool webman,
                      const std::string &freeSpace, const std::vector<XmbGame> &games,
                      const XmbView &chosen, const std::string &account)
{
    XmbLists lists;
    const MenuRows menu = MakeMenuRows(place, signedIn, webman, freeSpace, lists.scripts);
    const std::vector<GameRow> rows = signedIn ? KeyRows(games) : std::vector<GameRow>();
    // A file comes after those it opens, so the XMB never opens one that is not written yet.
    const auto add = [&lists](const std::string &name, const std::string &content)
    { lists.files.push_back(XmbFile{name, content}); };
    for (const XmbSort sort : kSorts)
    {
        add(XmbGamesVariant(sort), GamesDocument(rows, sort));
    }
    for (const XmbSort sort : kSorts)
    {
        for (const XmbGroup group : kGroups)
        {
            const XmbView view{sort, group};
            add(XmbSavesVariant(view), SavesDocument(place, rows, view, XmbGamesVariant(sort)));
            add(XmbMenuVariant(view), MenuDocument(place, menu, XmbSavesVariant(view)));
        }
    }
    add(xmbGamesFile, GamesDocument(rows, chosen.sort));
    add(xmbSavesFile, SavesDocument(place, rows, chosen, xmbGamesFile));
    add(xmbMenuFile, MenuDocument(place, menu, xmbSavesFile));
    add(xmbFolderFile,
        Document(View(
            CSU_FOLDER_VIEW,
            Table(CSU_FOLDER_KEY,
                  Pair("icon", place.folderIcon) + Pair("title", kFolderTitle) +
                      (signedIn && !account.empty() ? Pair("info", CutText(account, kInfoMaxBytes))
                                                    : std::string())),
            FolderItem(CSU_FOLDER_KEY, ViewSource(place, xmbMenuFile, kMenuView)))));
    AddSelectFiles(place, rows, add);
    add(xmbRowsFile, (menu.cloud ? CloudIndexLine(freeSpace) : std::string()) + RowsIndex(rows));
    return lists;
}

std::string XmbScriptText(const XmbPlace &place, const XmbScript &script)
{
    // A copy would keep the time the lists were written, and "log" adds to the file it names.
    // The launcher plugin starts the app as its icon does, whatever game is mounted; webMAN's own
    // start goes through /app_home, which a mounted game takes.
    return "del " + place.actionFile + "\nlogfile " + place.actionFile + "\nlog " + script.action +
           "\ndel " + place.launchRequest + "\nlogfile " + place.launchRequest + "\nlog launch\n";
}

std::string XmbCategoryEntry(const XmbPlace &place)
{
    return XmbCategoryElement(Escaped(ViewSource(place, xmbFolderFile, CSU_FOLDER_VIEW)));
}

std::vector<XmbGame> XmbGames(SaveBrowser &browser, const LocalStorage &storage,
                              const std::string &savedata, const DateStyle &style)
{
    std::vector<XmbGame> games;
    for (const CloudGame &game : browser.Games())
    {
        XmbGame listed{game.name, game.titleId, {}};
        for (const std::string &name : game.saves)
        {
            const CloudSave &cloudSave = browser.Save(name);
            const std::string icon = savedata + "/" + name + "/" + kSaveIcon;
            FileStatus iconStatus;
            XmbSave save;
            save.name = name;
            save.title = game.name;
            save.subtitle = cloudSave.texts.subtitle.empty()
                                ? name
                                : CutText(cloudSave.texts.subtitle, kSubtitleMaxBytes);
            save.updated = ShownTime(cloudSave.modified, style);
            save.size = SizeText(cloudSave.size);
            // As the Saved Data Utility's save rows show a save: when it was stored, two spaces,
            // its size; the sub-title shows in the info panel. The game's ID is on its folder's
            // row.
            save.info = save.updated + "  " + save.size;
            save.detail = CutText(ShownDetail(cloudSave.texts.detail), kDetailMaxBytes);
            save.modified = cloudSave.modified;
            save.titleId = game.titleId;
            save.downloaded = browser.Status(name) == SaveStatus::Same;
            save.icon = save.downloaded && storage.Status(icon, iconStatus) ? icon : std::string();
            listed.saves.push_back(save);
        }
        games.push_back(listed);
    }
    return games;
}
