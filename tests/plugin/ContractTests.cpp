// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What the app writes and the plugins read, and the other way round, each side's own code on both
 * ends: the app's selection views and rows' index read by the save menu, and the save menu's
 * actions for several saves and the view it keeps read by the app.
 */
#include "../Check.h"
#include "ConsoleFiles.h"
#include "Fakes.h"
#include "TestBatch.h"

#include "launcher/LauncherSetup.h"
#include "xmb/XmbLists.h"
#include "xmb/XmbPick.h"
#include "xmb/XmbScripts.h"

extern "C"
{
#include "app_action.h"
#include "csu_plugin_paths.h"
#include "destination.h"
#include "launcher_loaded_stamp.h"
#include "list_file_row_key.h"
#include "menu_target.h"
#include "row_index_find.h"
#include "save_batch.h"
#include "sdu_menu.h"
#include "vsh_types.h"
#include "xmb_view.h"
}

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <sys/stat.h>

namespace
{
/** The tests' logged-in user, whose home folder TEST_USER_SAVEDATA is in. */
const char kLoggedInUser[] = "00000001";
// The logged-in user's lists, as the app writes them into the user's save.
const XmbPlace kPlace{kLists,
                      CSU_XMB_DIR,
                      CSU_SCRIPT_DIR,
                      CSU_ACTION_FILE,
                      "/dev_hdd0/tmp/csu/launch",
                      CSU_CLOUD_PICTURE,
                      CSU_FOLDER_PICTURE,
                      CSU_VIEW_FILE};

/** Writes a set of lists, and the folder row's own file, as the app writes them with Cobra. */
void PutLists(const ConsoleFiles &files, const XmbLists &lists)
{
    for (const XmbFile &file : lists.files)
    {
        files.Put(kPlace.directory + file.name, file.content);
    }
    files.Put(kPlace.sharedDirectory + xmbFolderFile, XmbFolderFile(kPlace, CSU_CURRENT_DIR));
}
const char kBackslash = 0x5c;

XmbSave Save(const std::string &name, const std::string &subtitle, const std::string &modified,
             const std::string &detail)
{
    XmbSave save;
    save.name = name;
    save.title = "Game & <\"Title\">";
    save.subtitle = subtitle;
    save.updated = modified.substr(0, 10);
    save.size = "64 KB";
    save.info = save.updated + "  " + save.size;
    save.detail = detail;
    save.modified = modified;
    save.titleId = name.substr(0, 9);
    save.downloaded = false;
    return save;
}

/** The names a view's file lists, in its order, as the app wrote them. */
std::vector<std::string> ViewNames(const std::string &file)
{
    const std::string start = "<Pair key=\"Ps3SaveData:Common.fileName\"><String>";
    std::vector<std::string> names;
    for (std::size_t at = file.find(start); at != std::string::npos; at = file.find(start, at + 1))
    {
        const std::size_t name = at + start.size();
        names.push_back(file.substr(name, file.find('<', name) - name));
    }
    return names;
}

/** The action file's content once the save menu wrote it. */
std::string Action(const ConsoleFiles &files)
{
    return files.Get(CSU_ACTION_FILE);
}

/** A record's fields, as the rows' index has them, by the row's key. */
std::map<std::string, std::vector<std::string>> IndexByKey(const std::string &index)
{
    std::map<std::string, std::vector<std::string>> rows;
    std::istringstream lines(index);
    for (std::string line; std::getline(lines, line);)
    {
        std::vector<std::string> fields;
        std::istringstream parts(line);
        for (std::string field; std::getline(parts, field, '	');)
        {
            fields.push_back(field);
        }
        if (fields.size() > 4)
        {
            rows[fields[1]] = fields;
        }
    }
    return rows;
}
} // namespace

TEST(EveryRowOfEveryViewIsASaveOfItsOwnEvenAmongRowsAlike)
{
    // A and B show the same texts: one game, stored the same day, of the same size.
    std::vector<XmbGame> games{
        XmbGame{"Alpha",
                "BLES00001",
                {Save("BLES00001-A", "First", "2026-03-01T10:00:00.000Z", "a"),
                 Save("BLES00001-B", "Second", "2026-03-01T11:00:00.000Z", "b"),
                 Save("BLES00001-C", "Third", "2026-04-01T10:00:00.000Z", "c")}},
        XmbGame{
            "Beta", "BLUS00002", {Save("BLUS00002-D", "Fourth", "2026-05-01T10:00:00.000Z", "")}}};
    const std::vector<std::string> all{"BLES00001-A", "BLES00001-B", "BLES00001-C", "BLUS00002-D"};
    for (const XmbSort sort : {XmbSort::DateNewest, XmbSort::Title})
    {
        for (const XmbGroup group : {XmbGroup::ByTitle, XmbGroup::All})
        {
            const XmbLists lists =
                MakeXmbLists(kPlace, true, true, "", games, XmbView{sort, group});
            const ConsoleFiles files;
            PutLists(files, lists);
            const auto index = IndexByKey(files.Get(std::string(kPlace.directory) + xmbRowsFile));
            std::vector<std::string> shown;
            const auto read = [&](const std::string &url)
            {
                const int32_t rows = list_file_row_key_count(url.c_str());
                char key[LIST_FILE_ROW_KEY_BYTES];
                for (int32_t at = 0; at < rows; ++at)
                {
                    CHECK(list_file_row_key(url.c_str(), at, key));
                    const auto row = index.find(key);
                    CHECK(row != index.end());
                    if (row == index.end())
                    {
                        continue;
                    }
                    char *record =
                        row_index_find(kRows, row->second[3].c_str(), row->second[4].c_str(), key);
                    CHECK(record != nullptr);
                    if (record != nullptr)
                    {
                        const std::string text(record);
                        vsh_delete(record);
                        shown.push_back(text.substr(0, 2) == "S	" ? row->second[2] : "folder");
                    }
                }
                CHECK(!list_file_row_key(url.c_str(), rows, key));
            };
            const std::string saves = "xmb://localhost" + std::string(kPlace.directory) +
                                      xmbSavesFile + "#csu_saves_view";
            if (group == XmbGroup::ByTitle)
            {
                char key[LIST_FILE_ROW_KEY_BYTES];
                for (int32_t at = 0; at < list_file_row_key_count(saves.c_str()); ++at)
                {
                    CHECK(list_file_row_key(saves.c_str(), at, key));
                    read(saves + "." + key);
                }
            }
            else
            {
                read(saves);
            }
            std::sort(shown.begin(), shown.end());
            CHECK(shown == all);
            // The texts alone tell A and B apart nowhere.
            const auto a = std::find_if(index.begin(), index.end(), [](const auto &row)
                                        { return row.second[2] == "BLES00001-A"; });
            CHECK(a != index.end() && row_index_find(kRows, a->second[3].c_str(),
                                                     a->second[4].c_str(), nullptr) == nullptr);
        }
    }
}

TEST(EverySelectionViewTheAppWritesIsTheBatchThePluginReads)
{
    const std::string longDetail(5000, kBackslash);
    std::vector<XmbGame> games{
        XmbGame{
            "Alpha",
            "BLES00001",
            {Save("BLES00001-B", "Second\tslot", "2026-03-01T10:00:00.000Z", "Lv 2\nGold"),
             Save("BLES00001-A", "First", "2026-02-01T10:00:00.000Z", longDetail),
             Save("BLES00001-lower", "Odd", "2026-04-01T10:00:00.000Z", "x"),
             Save("BLES00001-" + std::string(40, 'Z'), "Long", "2026-01-01T10:00:00.000Z", "y")}},
        XmbGame{
            "Beta", "BLUS00002", {Save("BLUS00002-C", "Third", "2026-05-01T10:00:00.000Z", "")}}};
    const XmbLists lists = MakeXmbLists(kPlace, true, true, "", games,
                                        XmbView{XmbSort::DateNewest, XmbGroup::ByTitle});
    const ConsoleFiles files;
    PutLists(files, lists);
    std::map<std::string, std::string> texts;
    int views = 0;
    for (const XmbSort sort : {XmbSort::DateNewest, XmbSort::Title})
    {
        for (const char *game : {"", "BLES00001", "BLUS00002"})
        {
            ++views;
            // A view of its sort's file, which holds the other views too.
            const std::string view = XmbSelectView(sort, game);
            const std::string file = files.Get(kPlace.directory + XmbSelectFile(sort));
            const std::size_t start = file.find("<View id=\"" + view + "\">");
            const std::vector<std::string> expected =
                ViewNames(file.substr(start, file.find("</View>", start) - start));
            save_batch *batch = save_batch_of_view(view.c_str());
            CHECK(batch != nullptr);
            if (batch == nullptr)
            {
                continue;
            }
            bool same = batch->count == expected.size();
            for (std::uint32_t i = 0; same && i < batch->count; ++i)
            {
                same = expected[i] == batch->saves[i].name && !batch->saves[i].selected;
                save_batch_read_texts(
                    batch->saves[i].name,
                    [](const char *subtitle, const char *detail, void *data)
                    {
                        auto &found = *static_cast<std::map<std::string, std::string> *>(data);
                        found[subtitle] = detail;
                    },
                    &texts);
            }
            CHECK(same);
            save_batch_free(batch);
        }
    }
    // Both sorts, all saves and each game's.
    CHECK_EQUAL(6, views);
    // The plugin reads the texts the app wrote, unescaped, cut as the app cut them.
    CHECK_EQUAL(std::string("Lv 2\nGold"), texts["Second\tslot"]);
    CHECK_EQUAL(std::string(1023, kBackslash), texts["First"]);
    CHECK(texts.count("Odd") == 0 && texts.count("Long") == 0);
    CHECK_EQUAL(std::size_t(3), texts.size());
    // The game's batch has the saves an action may take, the one save's batch its one.
    save_batch *game = save_batch_of_game("BLES00001");
    CHECK(game != nullptr && game->count == 2);
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    CHECK(files.LeftNothing());
}

TEST(TheSavesInTheCloudRowIsFoundByItsKeyWithItsFreeSpace)
{
    const std::vector<XmbGame> games{XmbGame{
        "Alpha", "BLES00001", {Save("BLES00001-A", "First", "2026-03-01T10:00:00.000Z", "")}}};
    const ConsoleFiles files;
    PutLists(files, MakeXmbLists(kPlace, true, true, "11.8 GB / 15 GB", games,
                                 XmbView{XmbSort::DateNewest, XmbGroup::ByTitle}));
    // The menu's list as the XMB opens it: from the folder row of the app's category entry.
    const std::string menu = "xmb://localhost" CSU_FOLDER_LIST;
    char key[LIST_FILE_ROW_KEY_BYTES];
    bool found = false;
    for (int32_t at = 0; at < list_file_row_key_count(menu.c_str()) && !found; ++at)
    {
        // The index keeps no title of the row: only its key finds it, whatever the XMB shows.
        char *record = list_file_row_key(menu.c_str(), at, key)
                           ? row_index_find(kRows, "Stockage en ligne", "11.8 GB / 15 GB", key)
                           : nullptr;
        if (record != nullptr)
        {
            const std::string text(record);
            vsh_delete(record);
            found =
                text.compare(0, 2, "C\t") == 0 && text.find("11.8 GB / 15 GB") != std::string::npos;
        }
    }
    CHECK(found);
    // Signed out, the row is not listed, and the index has none.
    const ConsoleFiles out;
    for (const XmbFile &file : MakeXmbLists(kPlace, false, true, "", games,
                                            XmbView{XmbSort::DateNewest, XmbGroup::ByTitle})
                                   .files)
    {
        out.Put(kPlace.directory + file.name, file.content);
    }
    CHECK(out.Get(std::string(kPlace.directory) + xmbRowsFile).find("C\t") == std::string::npos);
    CHECK(files.LeftNothing());
}

TEST(TheUninstallRowIsTheAppsAloneAndThePluginsOfferNothingOnIt)
{
    for (const bool signedIn : {true, false})
    {
        const XmbLists lists = MakeXmbLists(kPlace, signedIn, true, "11.8 GB / 15 GB", {},
                                            XmbView{XmbSort::DateNewest, XmbGroup::ByTitle});
        const ConsoleFiles files;
        PutLists(files, lists);
        const std::string menu = "xmb://localhost" CSU_FOLDER_LIST;
        // The row is in the menu's list as the XMB opens it, its last.
        char key[LIST_FILE_ROW_KEY_BYTES];
        const int32_t rows = list_file_row_key_count(menu.c_str());
        CHECK(rows > 0 && list_file_row_key(menu.c_str(), rows - 1, key) &&
              std::string(key) == "csu_uninstall");
        // The index has no record of it, so the launcher opens no menu, page or upload on it: only
        // its webMAN script acts, leaving the action the app takes.
        char *record = row_index_find(
            kRows, "Uninstall Cloud Save Utility",
            "Removes Cloud Save Utility's XMB entries and helper from this PS3.", key);
        CHECK(record == nullptr);
        vsh_delete(record);
        const std::vector<XmbScript> scripts = XmbScripts();
        const auto script = std::find_if(scripts.begin(), scripts.end(), [](const XmbScript &row)
                                         { return row.key == "csu_uninstall"; });
        CHECK(script != scripts.end() &&
              XmbScriptText(kPlace, *script).find("\nlog " + std::string(xmbUninstall) + "\n") !=
                  std::string::npos);
        CHECK(files.LeftNothing());
    }
}

namespace
{
/** The icon field of a save's batch, read from the lists the app wrote; empty when not read. */
std::string BatchIcon(const std::string &name)
{
    save_batch *batch = save_batch_of_save(name.c_str());
    const std::string icon = batch != nullptr && batch->count == 1 ? batch->saves[0].icon : "";
    if (batch != nullptr)
    {
        save_batch_free(batch);
    }
    return icon;
}
} // namespace

TEST(EverySaveOfABatchHasTheIconOfItsXmbRow)
{
    const std::string file = "/dev_hdd0/home/00000001/savedata/BLES00001-OWN/ICON0.PNG";
    XmbSave own = Save("BLES00001-OWN", "Own", "2026-03-01T10:00:00.000Z", "");
    own.downloaded = true;
    own.icon = file;
    XmbSave has = Save("BLES00001-HAS", "Has", "2026-02-01T10:00:00.000Z", "");
    has.downloaded = true;
    const XmbLists lists = MakeXmbLists(
        kPlace, true, true, "",
        {XmbGame{"Alpha",
                 "BLES00001",
                 {own, has, Save("BLES00001-ONLY", "Only", "2026-01-01T10:00:00.000Z", "")}}},
        XmbView{XmbSort::DateNewest, XmbGroup::ByTitle});
    const ConsoleFiles files;
    PutLists(files, lists);
    CHECK_EQUAL(file, BatchIcon("BLES00001-OWN"));
    CHECK_EQUAL(std::string("item_tex_ps3util"), BatchIcon("BLES00001-HAS"));
    CHECK_EQUAL(std::string("tex_album_icon"), BatchIcon("BLES00001-ONLY"));
    CHECK(files.LeftNothing());
}

TEST(ASaveRecordWithEveryTextAtItsMostAndEscapedIsStillOneLineThePluginReads)
{
    // The texts that come from the cloud or the console, each at its most and every character
    // escaped; the key, the name and the game's ID are the app's own and never escaped.
    const std::string escaped(5000, kBackslash);
    XmbSave longest = Save("BLES00001-" + std::string(21, 'Z'), escaped, escaped, escaped);
    longest.title = longest.info = longest.updated = longest.size = escaped;
    longest.icon = "/" + escaped;
    const XmbLists lists =
        MakeXmbLists(kPlace, true, true, "", {XmbGame{"Alpha", "BLES00001", {longest}}},
                     XmbView{XmbSort::DateNewest, XmbGroup::ByTitle});
    const ConsoleFiles files;
    PutLists(files, lists);
    CHECK_EQUAL("/" + std::string(73, kBackslash), BatchIcon(longest.name));
    CHECK(files.LeftNothing());
}

TEST(EverySaveAndGameFolderDeleteIsTheBatchTheAppReads)
{
    std::vector<XmbGame> games{
        XmbGame{"Alpha",
                "BLES00001",
                {Save("BLES00001-B", "Second", "2026-03-01T10:00:00.000Z", ""),
                 Save("BLES00001-A", "First", "2026-02-01T10:00:00.000Z", "")}},
        XmbGame{
            "Beta", "BLUS00002", {Save("BLUS00002-C", "Third", "2026-05-01T10:00:00.000Z", "")}}};
    const XmbLists lists = MakeXmbLists(kPlace, true, true, "", games,
                                        XmbView{XmbSort::DateNewest, XmbGroup::ByTitle});
    const ConsoleFiles files;
    std::filesystem::create_directories(files.root + CSU_DATA_DIR);
    for (const XmbFile &file : lists.files)
    {
        files.Put(kPlace.directory + file.name, file.content);
    }
    const auto deleted = [&](save_batch *saves)
    {
        XmbBatch batch;
        const bool read = saves != nullptr &&
                          app_action_write_batch(APP_ACTION_DELETE_SAVES, saves) &&
                          ReadXmbBatch(Action(files), kLoggedInUser, batch);
        if (saves != nullptr)
        {
            save_batch_free(saves);
        }
        CHECK(read && batch.action == XmbBatchAction::Delete);
        std::sort(batch.names.begin(), batch.names.end());
        return batch.names;
    };
    // As a save's Delete and its game folder's write it: Delete Multiple's delete of their saves.
    CHECK(deleted(save_batch_of_save("BLUS00002-C")) == std::vector<std::string>{"BLUS00002-C"});
    CHECK(deleted(save_batch_of_game("BLES00001")) ==
          (std::vector<std::string>{"BLES00001-A", "BLES00001-B"}));
    CHECK(files.LeftNothing());
}

TEST(TheHooksTargetIsTheSaveTheSaveMenuCopiesFromItsPlace)
{
    const ConsoleFiles files;
    const std::string query = "xcb://localhost/query?limit=2048&cond=Ae+Ps3SaveData:Common.dirPath "
                              "/dev_usb000/PS3/SAVEDATA";
    char record[512];
    const sdu_menu_save save = {"BLES00001-A", "/dev_usb000/PS3/SAVEDATA", query.c_str(),
                                "SANDISK 32GB"};
    CHECK(sdu_menu_target_record(SDU_MENU_COPY_MULTIPLE, &save, record, sizeof record) > 0);
    CHECK(menu_target_write(MENU_PLACE_OTHER, xmb_view{XMB_VIEW_UNKNOWN, XMB_VIEW_UNKNOWN},
                            TEST_USER_LISTS, record));
    menu_target target;
    CHECK(menu_target_read(&target));
    CHECK(target.head.kind == ROW_INDEX_RECORD_LOCAL && target.head.acts);
    CHECK_EQUAL(std::string(1, ROW_INDEX_RECORD_LOCAL_COPY_MULTIPLE),
                std::string(menu_target_field(&target, ROW_INDEX_RECORD_FIELD_LOCAL_ACTION)));
    CHECK_EQUAL(std::string("BLES00001-A"),
                std::string(menu_target_field(&target, ROW_INDEX_RECORD_FIELD_SAVE_NAME)));
    CHECK_EQUAL(query, std::string(menu_target_field(&target, ROW_INDEX_RECORD_FIELD_LOCAL_QUERY)));
    CHECK_EQUAL(std::string("SANDISK 32GB"),
                std::string(menu_target_field(&target, ROW_INDEX_RECORD_FIELD_LOCAL_DEVICE)));
    destination source{DESTINATION_CLOUD, 0, nullptr};
    CHECK(destination_of_savedata(menu_target_field(&target, ROW_INDEX_RECORD_FIELD_LOCAL_FOLDER),
                                  &source) &&
          source.kind == DESTINATION_USB && source.number == 0);
    menu_target_free(&target);
    CHECK(files.LeftNothing());
}

TEST(EveryActionTheSaveMenuWritesIsTheBatchTheAppReads)
{
    const ConsoleFiles files;
    std::filesystem::create_directories(files.root + CSU_DATA_DIR);
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLUS00002_C"}, true));
    saves.batch()->saves[1].selected = 0;
    char line[32];
    const destination user{DESTINATION_USER, 2, nullptr};
    CHECK(app_action_copy_line(&user, line, sizeof line) > 0);
    CHECK(app_action_write_batch(line, saves.batch()));
    XmbBatch batch;
    CHECK(ReadXmbBatch(Action(files), kLoggedInUser, batch));
    CHECK(batch.action == XmbBatchAction::CopyToUser && batch.destination == "00000002");
    CHECK(batch.names == (std::vector<std::string>{"BLES00001-A", "BLUS00002_C"}));
    const destination usb{DESTINATION_USB, 7, nullptr};
    CHECK(app_action_copy_line(&usb, line, sizeof line) > 0);
    CHECK(app_action_write_batch(line, saves.batch()));
    CHECK(ReadXmbBatch(Action(files), kLoggedInUser, batch));
    CHECK(batch.action == XmbBatchAction::CopyToUsb && batch.destination == "007");
    CHECK(app_action_write_batch(APP_ACTION_DELETE_SAVES, saves.batch()));
    CHECK(ReadXmbBatch(Action(files), kLoggedInUser, batch));
    CHECK(batch.action == XmbBatchAction::Delete && batch.destination.empty() &&
          batch.names.size() == 2);
    CHECK(app_action_write_batch(APP_ACTION_UPLOAD_SAVES, saves.batch()));
    CHECK(ReadXmbBatch(Action(files), kLoggedInUser, batch));
    CHECK(batch.action == XmbBatchAction::Upload && batch.destination.empty() &&
          batch.names == (std::vector<std::string>{"BLES00001-A", "BLUS00002_C"}) &&
          batch.overwrites.empty());
    // A save the user chose to replace in the cloud is marked so, for the app to replace only it.
    saves.batch()->saves[2].overwrite = 1;
    CHECK(app_action_write_batch(APP_ACTION_UPLOAD_SAVES, saves.batch()));
    CHECK(Action(files) == "upload\nBLES00001-A\n+BLUS00002_C");
    CHECK(ReadXmbBatch(Action(files), kLoggedInUser, batch));
    CHECK(batch.names == (std::vector<std::string>{"BLES00001-A", "BLUS00002_C"}) &&
          batch.overwrites == (std::vector<std::string>{"BLUS00002_C"}));
    // A USB device's saves go up by its digits; the logged-in user's by the plain line.
    CHECK(app_action_upload_line(&usb, line, sizeof line) > 0);
    CHECK(app_action_write_batch(line, saves.batch()));
    CHECK(Action(files) == "upload:usb:007\nBLES00001-A\n+BLUS00002_C");
    CHECK(ReadXmbBatch(Action(files), kLoggedInUser, batch));
    CHECK(batch.action == XmbBatchAction::Upload && batch.destination == "007" &&
          UploadSource(batch) == "/dev_usb007/PS3/SAVEDATA");
    // A copy replaces the marked save of the logged-in user or of a USB device; never another
    // user's, whose batch is refused whole.
    const destination self{DESTINATION_USER, 1, nullptr};
    CHECK(app_action_copy_line(&self, line, sizeof line) > 0);
    CHECK(app_action_write_batch(line, saves.batch()));
    CHECK(ReadXmbBatch(Action(files), kLoggedInUser, batch));
    CHECK(batch.action == XmbBatchAction::CopyToUser &&
          batch.overwrites == (std::vector<std::string>{"BLUS00002_C"}));
    CHECK(app_action_copy_line(&usb, line, sizeof line) > 0);
    CHECK(app_action_write_batch(line, saves.batch()));
    CHECK(ReadXmbBatch(Action(files), kLoggedInUser, batch));
    CHECK(batch.action == XmbBatchAction::CopyToUsb &&
          batch.overwrites == (std::vector<std::string>{"BLUS00002_C"}));
    CHECK(app_action_copy_line(&user, line, sizeof line) > 0);
    CHECK(app_action_write_batch(line, saves.batch()));
    CHECK(!ReadXmbBatch(Action(files), kLoggedInUser, batch));
    CHECK(app_action_upload_line(&user, line, sizeof line) > 0);
    CHECK_EQUAL(std::string("upload"), std::string(line));
    // A destination's number wider than its digits, or no room: no line, so no action.
    const destination wide{DESTINATION_USB, 1000, nullptr};
    CHECK_EQUAL(std::size_t(0), app_action_copy_line(&wide, line, sizeof line));
    CHECK_EQUAL(std::size_t(0), app_action_upload_line(&wide, line, sizeof line));
    CHECK_EQUAL(std::size_t(0), app_action_copy_line(&user, line, 12));
    // A name the app would refuse is never written: nothing is left for it to read.
    TestBatch odd(Saves({"BLES00001-A", "../BLES00001-B"}, true));
    std::remove((files.root + CSU_ACTION_FILE).c_str());
    CHECK(!app_action_write_batch(APP_ACTION_DELETE_SAVES, odd.batch()));
    CHECK(!files.Has(CSU_ACTION_FILE));
    CHECK(files.LeftNothing());
}

TEST(TheViewThePluginKeepsIsTheViewTheAppReads)
{
    const ConsoleFiles files;
    std::filesystem::create_directories(files.root + CSU_DATA_DIR);

    const int written = xmb_view_write(xmb_view{'t', 'a'});

    CHECK(written);
    const XmbView read = ParseXmbView(files.Get(CSU_VIEW_FILE));
    CHECK(read.sort == XmbSort::Title && read.group == XmbGroup::All);
}

TEST(TheLaunchersNoteOfItsFileIsTheStampTheAppMakes)
{
    ConsoleFiles files;
    std::filesystem::create_directories(files.root + CSU_APP_DIR "plugins");
    files.Put(CSU_LAUNCHER_BUNDLED, "plugin");
    struct stat found;
    CHECK(stat((files.root + CSU_LAUNCHER_BUNDLED).c_str(), &found) == 0);

    const int noted = launcher_loaded_stamp_note();

    CHECK(noted);
    CHECK_EQUAL(LauncherStamp({static_cast<unsigned long long>(found.st_size), found.st_mtime}),
                files.Get(CSU_LAUNCHER_LOADED));
    CHECK(files.LeftNothing());
}
