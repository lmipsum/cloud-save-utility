// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The save menu's own logic on the PC: a copy's conflicts and its last save, the destinations'
 * folders, the view the user chose, which saves a page may select, stored times and the system
 * database's fields.
 */
#include "../Check.h"
#include "ConsoleFiles.h"
#include "TestBatch.h"

extern "C"
{
#include "copy_conflict.h"
#include "csu_plugin_paths.h"
#include "db_field.h"
#include "db_row_time.h"
#include "destination.h"
#include "save_batch.h"
#include "select_made_rows.h"
#include "vsh_types.h"
#include "xmb_view.h"
}

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

TEST(ConflictsInTheCloudAreTheSavesItHasAndOnlyThoseAnsweredOverwriteAreReplaced)
{
    TestBatch cloud(Saves({"BLES00001-A", "BLES00001-C", "BLES00001-D"}, false));
    const destination where{DESTINATION_CLOUD, 0, cloud.batch()};
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C", "BLES00001-D"}, true));
    save_batch *picked = saves.batch();
    CHECK_EQUAL(3u, copy_conflict_count(&where, picked));
    CHECK_EQUAL(0u, copy_conflict_next(&where, picked, 0));
    CHECK_EQUAL(2u, copy_conflict_next(&where, picked, 1));
    // Overwrite on the first: it stays selected, marked; the next conflict is C.
    CHECK_EQUAL(2u, copy_conflict_answer(&where, picked, 0, 1, 0));
    CHECK(picked->saves[0].selected && picked->saves[0].overwrite);
    // Do Not Save with Apply to All: C and D stay behind, and no conflict is left.
    CHECK_EQUAL(4u, copy_conflict_answer(&where, picked, 2, 0, 1));
    CHECK(!picked->saves[2].selected && !picked->saves[2].overwrite && !picked->saves[3].selected);
    // B, which the cloud has not, goes as it was, unmarked.
    CHECK(picked->saves[1].selected && !picked->saves[1].overwrite);
    // Overwrite with Apply to All marks every conflict after it too.
    TestBatch again(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C", "BLES00001-D"}, true));
    CHECK_EQUAL(4u, copy_conflict_answer(&where, again.batch(), 0, 1, 1));
    CHECK(again.batch()->saves[2].overwrite && again.batch()->saves[3].overwrite &&
          !again.batch()->saves[1].overwrite);
    // A cloud read as empty has no conflict.
    TestBatch none(std::vector<batch_save>{});
    const destination empty{DESTINATION_CLOUD, 0, none.batch()};
    CHECK_EQUAL(4u, copy_conflict_next(&empty, picked, 0));
}

TEST(ASaveIsTheLastOfACopyOnlyWhenNoSaveAfterItIsSelected)
{
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C"}, true));
    saves.batch()->saves[2].selected = 0;

    const int firstIsLast = copy_conflict_is_last(saves.batch(), 0);
    const int secondIsLast = copy_conflict_is_last(saves.batch(), 1);

    CHECK(!firstIsLast);
    CHECK(secondIsLast);
}

TEST(AUsersRootIsTheirHomeFolderByItsEightDigits)
{
    const destination user{DESTINATION_USER, 2, nullptr};
    char path[32];

    const std::size_t length = destination_root(&user, path, sizeof path);

    CHECK_EQUAL(std::string("/dev_hdd0/home/00000002"), std::string(path));
    CHECK_EQUAL(std::strlen(path), length);
}

TEST(AUsbDevicesRootIsItsFolderByItsThreeDigits)
{
    const destination usb{DESTINATION_USB, 7, nullptr};
    char path[32];

    const std::size_t length = destination_root(&usb, path, sizeof path);

    CHECK_EQUAL(std::string("/dev_usb007"), std::string(path));
    CHECK_EQUAL(std::strlen(path), length);
}

TEST(TheViewThePluginKeepsIsReadBackAsItWasKept)
{
    const ConsoleFiles files;
    std::filesystem::create_directories(files.root + CSU_DATA_DIR);
    CHECK(xmb_view_write(xmb_view{'t', 'a'}));

    const xmb_view read = xmb_view_read();

    CHECK(read.sort == 't' && read.group == 'a');
}

TEST(NoViewKeptIsReadAsNewestFirstInAFolderPerGame)
{
    const ConsoleFiles files;

    const xmb_view read = xmb_view_read();

    CHECK(read.sort == 'd' && read.group == 't');
}

TEST(AViewLetterOfNoneOfItsSetGivesWayToTheSetsFirstAndTheOtherStays)
{
    const ConsoleFiles files;
    std::filesystem::create_directories(files.root + CSU_DATA_DIR);
    files.Put(CSU_VIEW_FILE, "xa");

    const xmb_view read = xmb_view_read();

    CHECK(read.sort == 'd' && read.group == 'a');
}

TEST(OnlySavesWhoseRowsTheListMadeAreSelectableAndAFullTableLeavesItsSaveOut)
{
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C"}, false));
    save_batch *batch = saves.batch();
    for (uint32_t i = 0; i < batch->count; ++i)
    {
        batch->saves[i].unseen = 1;
    }
    select_made_rows made{};
    int items[SELECT_MADE_ROWS_MAX + 1];
    // As many rows as saves are not yet those saves: none is listed by the count alone.
    CHECK(select_made_rows_note_list(batch, 3) && batch->listed == 3);
    CHECK(!select_made_rows_note_list(batch, 3));
    save_batch_select_all(batch, 1);
    uint32_t kilobytes = 0;
    CHECK_EQUAL(0u, save_batch_selected(batch, &kilobytes));
    // A row made is its save: listed, selectable, found by its item.
    CHECK(select_made_rows_note(&made, batch, &items[0], 1) == &batch->saves[1]);
    CHECK(!batch->saves[1].unseen && select_made_rows_save(&made, batch, &items[0]) == 1);
    save_batch_select_all(batch, 1);
    CHECK(save_batch_selected(batch, &kilobytes) == 1 && batch->saves[1].selected);
    // A row of no save of the batch is none; a row let go of is forgotten.
    CHECK(select_made_rows_note(&made, batch, &items[1], batch->count) == nullptr);
    CHECK_EQUAL(batch->count, select_made_rows_save(&made, batch, &items[1]));
    select_made_rows_forget(&made, &items[0]);
    CHECK_EQUAL(batch->count, select_made_rows_save(&made, batch, &items[0]));
    // With the table full, the save of one more row is left unlisted and unselected.
    for (int i = 0; i < SELECT_MADE_ROWS_MAX; ++i)
    {
        CHECK(select_made_rows_note(&made, batch, &items[i], 0) != nullptr);
    }
    batch->saves[2].unseen = 0;
    batch->saves[2].selected = 1;
    CHECK(select_made_rows_note(&made, batch, &items[SELECT_MADE_ROWS_MAX], 2) == nullptr);
    CHECK(batch->saves[2].unseen && !batch->saves[2].selected);
    CHECK_EQUAL(batch->count, select_made_rows_save(&made, batch, &items[SELECT_MADE_ROWS_MAX]));
}

TEST(AStoredTimeIsShownOnlyWithEveryFieldInItsRange)
{
    // Seconds, minutes, hours, the day, the month from 0 and the years from 1900, big-endian.
    const auto bytes = [](std::vector<int32_t> fields)
    {
        std::vector<uint8_t> out;
        for (int32_t field : fields)
        {
            for (int shift = 24; shift >= 0; shift -= 8)
            {
                out.push_back(static_cast<uint8_t>(static_cast<uint32_t>(field) >> shift));
            }
        }
        return out;
    };
    db_row_time time{};
    CHECK(db_row_time_read(bytes({7, 11, 10, 27, 10, 126}).data(), &time));
    CHECK(time.year == 2026 && time.month == 11 && time.day == 27 && time.hour == 10 &&
          time.minute == 11 && time.second == 7);
    CHECK(!db_row_time_read(bytes({7, 60, 10, 27, 10, 126}).data(), &time));
    CHECK(!db_row_time_read(bytes({7, -1, 10, 27, 10, 126}).data(), &time));
    CHECK(!db_row_time_read(bytes({60, 11, 10, 27, 10, 126}).data(), &time));
    CHECK(!db_row_time_read(bytes({7, 11, 24, 27, 10, 126}).data(), &time));
    CHECK(!db_row_time_read(bytes({7, 11, 10, 0, 10, 126}).data(), &time));
    CHECK(!db_row_time_read(bytes({7, 11, 10, 27, 12, 126}).data(), &time));
    CHECK(!db_row_time_read(bytes({7, 11, 10, 27, 10, 8100}).data(), &time));
}

TEST(SelectAllTakesTheSavesTheDatabaseListsAndOnlyTheUsersOwnFolders)
{
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C", "BLES00001-D"}, false));
    save_batch *batch = saves.batch();
    for (uint32_t i = 0; i < batch->count; ++i)
    {
        batch->saves[i].unseen = 1;
    }
    batch->saves[3].locked = 1;
    // The database's answer: A and C, the locked D, and a name no folder of the batch has.
    std::vector<queried_save> listed(4);
    const std::vector<std::pair<const char *, uint32_t>> answer{
        {"BLES00001-C", 30}, {"BLES00009-GONE", 9}, {"BLES00001-A", 10}, {"BLES00001-D", 1}};
    for (std::size_t i = 0; i < answer.size(); ++i)
    {
        std::snprintf(listed[i].name, sizeof listed[i].name, "%s", answer[i].first);
        listed[i].kilobytes = answer[i].second;
        listed[i].sized = 1;
    }
    save_batch_place_query(batch, listed.data(), 4);
    CHECK(listed[0].at == 2 && listed[1].at == batch->count && listed[2].at == 0 &&
          listed[3].at == 3);
    save_batch_note_query(batch, listed.data(), 4);
    CHECK(batch->query_known);
    // Select All takes A and C at once, with the database's sizes; not B, which it does not list,
    // nor the locked save, nor a name the user has no folder of.
    save_batch_select_all(batch, 1);
    uint32_t kilobytes = 0;
    CHECK(save_batch_selected(batch, &kilobytes) == 2 && kilobytes == 40);
    CHECK(batch->saves[0].selected && !batch->saves[1].selected && batch->saves[2].selected &&
          !batch->saves[3].selected);
    // B, once its row is made, can be ticked by hand, but Select All still leaves it out.
    batch->saves[1].unseen = 0;
    save_batch_select_all(batch, 1);
    CHECK(!batch->saves[1].selected);
    // A record without a size leaves the folder's.
    TestBatch unsized(Saves({"BLES00001-A"}, false));
    queried_save bare{};
    std::snprintf(bare.name, sizeof bare.name, "%s", "BLES00001-A");
    save_batch_place_query(unsized.batch(), &bare, 1);
    save_batch_note_query(unsized.batch(), &bare, 1);
    CHECK(unsized.batch()->saves[0].kilobytes == 1 && unsized.batch()->saves[0].queried);
    // Without an answer, Select All takes the saves the list has shown.
    TestBatch shown(Saves({"BLES00001-A", "BLES00001-B"}, false));
    shown.batch()->saves[0].unseen = 1;
    save_batch_select_all(shown.batch(), 1);
    CHECK(!shown.batch()->saves[0].selected && shown.batch()->saves[1].selected);
}

TEST(DatabaseFieldsAreTextsWithOrWithoutTheirNulAndSizesOfEightBytes)
{
    const auto bytes = [](const std::string &text)
    { return std::vector<uint8_t>(text.begin(), text.end()); };
    const std::string folder = "/dev_hdd0/home/00000001/savedata";
    std::vector<uint8_t> exact = bytes(folder);
    std::vector<uint8_t> with_nul = bytes(folder + std::string(1, '\0'));
    std::vector<uint8_t> padded = bytes(folder + std::string(3, '\0'));
    std::vector<uint8_t> longer = bytes(folder + "/X");
    std::vector<uint8_t> after_nul = bytes(folder + std::string(1, '\0') + "X");
    CHECK(db_field_is(exact.data(), exact.size(), folder.c_str()));
    CHECK(db_field_is(with_nul.data(), with_nul.size(), folder.c_str()));
    CHECK(db_field_is(padded.data(), padded.size(), folder.c_str()));
    CHECK(!db_field_is(longer.data(), longer.size(), folder.c_str()));
    CHECK(!db_field_is(after_nul.data(), after_nul.size(), folder.c_str()));
    CHECK(!db_field_is(exact.data(), exact.size() - 1, folder.c_str()));
    CHECK(!db_field_is(nullptr, 0, folder.c_str()));
    char name[SAVE_FOLDER_NAME_MAX + 1];
    std::vector<uint8_t> save = bytes("BLES00001-A");
    std::vector<uint8_t> save_nul = bytes(std::string("BLES00001-A") + std::string(2, '\0'));
    CHECK(db_field_name(save.data(), save.size(), name) == 11 &&
          std::string(name) == "BLES00001-A");
    CHECK(db_field_name(save_nul.data(), save_nul.size(), name) == 11);
    std::vector<uint8_t> trailing = bytes(std::string("BLES00001-A") + std::string(1, '\0') + "B");
    std::vector<uint8_t> too_long = bytes(std::string(SAVE_FOLDER_NAME_MAX + 1, 'A'));
    std::vector<uint8_t> longest = bytes(std::string(SAVE_FOLDER_NAME_MAX, 'A'));
    std::vector<uint8_t> path = bytes("../BLES00001-A");
    CHECK(db_field_name(trailing.data(), trailing.size(), name) == 0 && name[0] == '\0');
    CHECK(db_field_name(too_long.data(), too_long.size(), name) == 0);
    CHECK(db_field_name(longest.data(), longest.size(), name) == SAVE_FOLDER_NAME_MAX);
    CHECK(db_field_name(path.data(), path.size(), name) == 0);
    CHECK(db_field_name(nullptr, 4, name) == 0);
    uint32_t kilobytes = 7;
    const uint8_t size[8] = {0, 0, 0, 0, 0, 0, 0, 51};
    const uint8_t huge[8] = {0, 0, 0, 1, 0, 0, 0, 51};
    CHECK(db_field_kilobytes(size, 8, &kilobytes) && kilobytes == 51);
    kilobytes = 7;
    CHECK(!db_field_kilobytes(huge, 8, &kilobytes) && kilobytes == 7);
    CHECK(!db_field_kilobytes(size, 4, &kilobytes) && !db_field_kilobytes(nullptr, 8, &kilobytes));
}

TEST(AViewsLettersGoIntoAListFilesNameInCapitalsAndComeBackAsTheyWere)
{
    for (const char letter : std::string(XMB_VIEW_SORT_LETTERS XMB_VIEW_GROUP_LETTERS))
    {
        const char inName = xmb_view_file_letter(letter);
        CHECK(inName >= 'A' && inName <= 'Z');
        CHECK_EQUAL(letter, xmb_view_letter_of_file(inName));
    }
    // Any other byte stays as it is, so a name's other bytes are never taken for a view's letter.
    for (const char other : {'-', '_', '0', '.', '\0'})
    {
        CHECK_EQUAL(other, xmb_view_file_letter(other));
        CHECK_EQUAL(other, xmb_view_letter_of_file(other));
    }
    CHECK_EQUAL('d', xmb_view_letter_of_file('D'));
    CHECK_EQUAL('Z', xmb_view_file_letter('z'));
}
