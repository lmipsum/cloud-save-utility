// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The plugins' pure units on the PC: what they keep between their rounds and modules, the text
 * helpers, the menus and rows they offer, what they read of saves, and the decisions and layouts
 * they make without the VSH.
 */
#include "../Check.h"
#include "ConsoleFiles.h"
#include "Fakes.h"

extern "C"
{
#include "batch_ended.h"
#include "csu_file.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "current_lists_rule.h"
#include "destination.h"
#include "focus_settle.h"
#include "game_front_rule.h"
#include "group_icon.h"
#include "heap_address_file.h"
#include "list_files.h"
#include "local_saves.h"
#include "menu_rows.h"
#include "menu_target.h"
#include "overwrite_layout.h"
#include "row_index_find.h"
#include "save_batch.h"
#include "sdu_menu.h"
#include "sdu_queries.h"
#include "select_row_texts.h"
#include "sfo.h"
#include "upload_query.h"
#include "user_lists.h"
#include "utf8.h"
#include "vsh_types.h"
}

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace
{
/** An address on the VSH's heap, as the console has them; nothing is read or written there. */
void *HeapAddress(std::uint32_t address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

/** The objects a round freed, by their addresses. */
std::vector<std::uint32_t> &Freed()
{
    static std::vector<std::uint32_t> freed;
    return freed;
}

void RecordFree(void *object)
{
    Freed().push_back(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(object)));
}

/** A launcher round, with the objects it freed. */
std::vector<std::uint32_t> Round()
{
    Freed().clear();
    batch_ended_round(64, RecordFree);
    return Freed();
}

/** A save's record of the row index, its fields as the app writes them. */
std::string Record(const std::string &kind, const std::string &name, const std::string &game)
{
    return kind + "\tk_" + name + "\t" + name + "\tGame\t01/11/2026  1 KB\tSub\t01/11/2026" +
           "\t1 KB\tDetail\t" + game + "\ttex_album_icon\n";
}

/** A save's record as Record writes it, ending before its icon, which the plugin still takes. */
std::string RecordWithoutIcon(const std::string &name, const std::string &game)
{
    std::string record = Record("S", name, game);
    return record.erase(record.rfind('\t')) + "\n";
}

/** The lower list's rows the menu offers for a record. */
int LowerRows(const std::string &record)
{
    if (!menu_target_write(MENU_PLACE_CLOUD, xmb_view{'d', 't'}, TEST_USER_LISTS, record.c_str()))
    {
        return -1;
    }
    menu_head head;
    return menu_target_peek(&head) ? menu_row_count(&head, MENU_LIST_LOWER) : -1;
}
} // namespace

TEST(HeapAddressIsKeptWithItsMarkAndTakenOnlyOnTheHeap)
{
    const ConsoleFiles files;
    const char path[] = "/dev_hdd0/tmp/address";
    CHECK(heap_address_file_write(path, HeapAddress(0x2abc0010)));
    CHECK_EQUAL(std::string("csut2abc0010"), files.Get(path));
    CHECK(heap_address_file_read(path, 16) == HeapAddress(0x2abc0010));
    // Not aligned, not on the heap, no room for the object's size, not marked, cut short.
    files.Put(path, "csut2abc0012");
    CHECK(heap_address_file_read(path, 16) == nullptr);
    files.Put(path, "csut10000000");
    CHECK(heap_address_file_read(path, 16) == nullptr);
    files.Put(path, "csut2ffffff0");
    CHECK(heap_address_file_read(path, 0x20) == nullptr);
    CHECK(heap_address_file_read(path, 8) == HeapAddress(0x2ffffff0));
    files.Put(path, "abcd2abc0010");
    CHECK(heap_address_file_read(path, 16) == nullptr);
    files.Put(path, "csut2abc00");
    CHECK(heap_address_file_read(path, 16) == nullptr);
    files.Put(path, "csut2abc001g");
    CHECK(heap_address_file_read(path, 16) == nullptr);
    CHECK(heap_address_file_read("/dev_hdd0/tmp/missing", 16) == nullptr);
    CHECK(heap_address_file_range_valid(0x20000000, 0x10) &&
          !heap_address_file_range_valid(0x1ffffff0, 0x10) &&
          !heap_address_file_range_valid(0x2ffffff0, 0x10));
}

TEST(ATextOfALengthEqualsOnlyTheWholeOfAnother)
{
    // Only the length's bytes are read: what follows them is no part of the text.
    const char text[] = "releasex";
    CHECK(csu_text_equals_n(text, 7, "release"));
    CHECK(!csu_text_equals_n(text, 8, "release"));
    CHECK(!csu_text_equals_n(text, 6, "release"));
    CHECK(!csu_text_equals_n(text, 7, "relearn"));
    CHECK(csu_text_equals_n(text, 0, ""));
    CHECK(!csu_text_equals_n(text, 0, "r"));
}

TEST(DecimalNumbersAreWrittenWholeOrNotAtAll)
{
    char text[8] = "ab";
    CHECK_EQUAL(std::size_t(5), csu_text_put_decimal(text, 2, sizeof text, 7, 3));
    CHECK_EQUAL(std::string("ab007"), std::string(text));
    // No room for the whole number with its NUL: the text stays as it was.
    CHECK_EQUAL(std::size_t(5), csu_text_put_decimal(text, 5, sizeof text, 1234, 0));
    CHECK_EQUAL(std::string("ab007"), std::string(text));
    CHECK_EQUAL(std::size_t(7), csu_text_put_decimal(text, 5, sizeof text, 12, 2));
    CHECK_EQUAL(std::string("ab00712"), std::string(text));
    // A number wider than its digits keeps all its digits.
    char wide[16] = "";
    CHECK_EQUAL(std::size_t(4), csu_text_put_decimal(wide, 0, sizeof wide, 1234, 3));
    CHECK_EQUAL(std::string("1234"), std::string(wide));
    CHECK_EQUAL(std::size_t(10), csu_text_put_decimal(wide, 0, sizeof wide, 4294967295u, 0));
}

TEST(ATextHasAnotherAnywhereInItWhole)
{
    CHECK(csu_text_contains("abcdef", "abc") && csu_text_contains("abcdef", "cd") &&
          csu_text_contains("abcdef", "def") && csu_text_contains("abcdef", "abcdef"));
    // A part only begun at the end, longer than the text, or alike but for one character.
    CHECK(!csu_text_contains("abcdef", "efg") && !csu_text_contains("abc", "abcd") &&
          !csu_text_contains("abcdef", "acd") && !csu_text_contains("", "a"));
    CHECK(csu_text_contains("abc", "") && csu_text_contains("", ""));
}

TEST(ATextIsFoundWhereItFirstStarts)
{
    const char text[] = "a=1 b=2 b=3";

    CHECK(csu_text_find(text, "b=") == text + 4);
    CHECK(csu_text_find(text, "") == text);
    CHECK(csu_text_find(text, "c=") == nullptr && csu_text_find(text, "b=34") == nullptr);
}

TEST(Utf16IsWrittenFromUtf8AsFarAsItsRoomGoes)
{
    unsigned short units[8];
    CHECK_EQUAL(4u, utf16_from_utf8("PS3\xe2\x84\xa2", units, 8));
    CHECK(units[3] == 0x2122 && units[4] == 0);
    CHECK_EQUAL(3u, utf16_from_utf8("Cloud", units, 4));
    CHECK(units[0] == 'C' && units[2] == 'o' && units[3] == 0);
}

TEST(Utf16FromUtf8EndsAtTheFirstCharacterThatDoesNotFit)
{
    unsigned short units[2] = {0xAAAA, 0xAAAA};

    // U+1F600 needs a surrogate pair, which leaves no unit for the NUL; the "a" after it would fit.
    const std::size_t length = utf16_from_utf8("\xf0\x9f\x98\x80"
                                               "a",
                                               units, 2);

    CHECK_EQUAL(0u, length);
    CHECK(units[0] == 0);
}

TEST(Utf8IsWrittenFromUtf16NulEnded)
{
    const unsigned short units[] = {'P', 'S', '3', 0x2122, 0};
    char text[16];
    std::memset(text, 'x', sizeof text);

    const std::size_t length = utf8_from_utf16(units, text, sizeof text);

    CHECK_EQUAL(6u, length);
    CHECK_EQUAL(std::string("PS3\xe2\x84\xa2"), std::string(text));
}

TEST(Utf8FromUtf16EndsAtTheFirstCharacterThatDoesNotFit)
{
    const unsigned short units[] = {'a', 0x2122, 'b', 0};
    char text[4];
    std::memset(text, 'x', sizeof text);

    // U+2122 takes three bytes, which leaves none for the NUL; the "b" after it would fit.
    const std::size_t length = utf8_from_utf16(units, text, sizeof text);

    CHECK_EQUAL(1u, length);
    CHECK_EQUAL(std::string("a"), std::string(text));
}

TEST(Utf8FromUtf16WithoutRoomLeavesTheTextUntouched)
{
    const unsigned short units[] = {'a', 0};
    char text = 'x';

    const std::size_t length = utf8_from_utf16(units, &text, 0);

    CHECK_EQUAL(0u, length);
    CHECK(text == 'x');
}

TEST(Utf8AppendedFromUtf16GoesOnFromTheTextsEndAndNeedsNoNul)
{
    // The units go on past the count, as a paf string's may.
    const unsigned short units[] = {'b', 'c', 'x'};
    char text[8] = "a";

    const std::size_t length = utf8_append_utf16(text, 1, sizeof text, units, 2);

    CHECK_EQUAL(3u, length);
    CHECK_EQUAL(std::string("abc"), std::string(text));
}

TEST(Utf8FitCutsBeforeACharacterThatDoesNotFitWhole)
{
    // "a", then U+00E9 in two bytes: with room for two bytes and the NUL, only "a" fits whole.
    const char text[] = "a\xC3\xA9";

    CHECK_EQUAL(3u, utf8_fit(text, 3, 4));
    CHECK_EQUAL(1u, utf8_fit(text, 3, 3));
    CHECK_EQUAL(1u, utf8_fit(text, 3, 2));
    CHECK_EQUAL(0u, utf8_fit(text, 3, 1));
}

TEST(Utf8FitLeavesOutLongerCharactersCutShortAndBytesOfNone)
{
    // U+20AC in three bytes and U+1F600 in four, each cut by the room or by the text's end.
    const char euro[] = "a\xE2\x82\xAC";
    const char face[] = "a\xF0\x9F\x98\x80";

    CHECK_EQUAL(4u, utf8_fit(euro, 4, 5));
    CHECK_EQUAL(1u, utf8_fit(euro, 4, 4));
    CHECK_EQUAL(1u, utf8_fit(euro, 3, 8));
    CHECK_EQUAL(5u, utf8_fit(face, 5, 6));
    CHECK_EQUAL(1u, utf8_fit(face, 5, 5));
    CHECK_EQUAL(0u, utf8_fit("\x82\xAC", 2, 8));
}

TEST(Utf16LengthCountsTheUnitsBeforeTheNul)
{
    const unsigned short units[] = {0xD83D, 0xDE00, 'a', 0};

    CHECK_EQUAL(3u, utf16_length(units));
}

TEST(Utf16CopyTakesAsMuchAsFitsWithItsNul)
{
    const unsigned short text[] = {'a', 'b', 'c', 0};
    unsigned short units[3] = {0xAAAA, 0xAAAA, 0xAAAA};

    const std::size_t length = utf16_copy(units, 3, text);

    CHECK_EQUAL(2u, length);
    CHECK(units[0] == 'a' && units[1] == 'b' && units[2] == 0);
}

TEST(Utf16CopyOfNoTextIsEmpty)
{
    unsigned short units[2] = {0xAAAA, 0xAAAA};

    const std::size_t length = utf16_copy(units, 2, nullptr);

    CHECK_EQUAL(0u, length);
    CHECK(units[0] == 0);
}

TEST(Utf16CopyWithoutRoomWritesNothing)
{
    const unsigned short text[] = {'a', 0};
    unsigned short unit = 0xAAAA;

    const std::size_t length = utf16_copy(&unit, 0, text);

    CHECK_EQUAL(0u, length);
    CHECK(unit == 0xAAAA);
}

TEST(Utf8PutWritesACharacterBeyondTheFirstPlaneInFourBytes)
{
    char text[8] = {};

    const std::size_t length = utf8_put(text, 0, sizeof text, 0x1F600);

    CHECK_EQUAL(4u, length);
    CHECK_EQUAL(std::string("\xf0\x9f\x98\x80"), std::string(text));
}

TEST(Utf8PutLeavesOutACharacterWithoutRoomForItAndTheNul)
{
    char text[3] = {'x', 'x', 'x'};

    const std::size_t length = utf8_put(text, 0, sizeof text, 0x2122);

    CHECK_EQUAL(0u, length);
    CHECK(text[0] == 'x');
}

TEST(Utf16NextJoinsASurrogatePairIntoOneCharacter)
{
    const unsigned short units[] = {0xD83D, 0xDE00};
    std::size_t index = 0;

    const unsigned int code = utf16_next(units, 2, &index);

    CHECK_EQUAL(0x1F600u, code);
    CHECK_EQUAL(2u, index);
}

TEST(Utf16NextTakesAHighSurrogateAtTheEndAsTheReplacementCharacter)
{
    // The low half is beyond the count given, so it is not read.
    const unsigned short units[] = {0xD83D, 0xDE00};
    std::size_t index = 0;

    const unsigned int code = utf16_next(units, 1, &index);

    CHECK_EQUAL(0xFFFDu, code);
    CHECK_EQUAL(1u, index);
}

TEST(Utf16NextTakesALoneLowSurrogateAsTheReplacementCharacter)
{
    const unsigned short units[] = {0xDE00, 'a'};
    std::size_t index = 0;

    const unsigned int code = utf16_next(units, 2, &index);

    CHECK_EQUAL(0xFFFDu, code);
    CHECK_EQUAL(1u, index);
}

TEST(EndedFlowIsFreedOnlyARoundAfterItsFileWasFirstSeen)
{
    const ConsoleFiles files;
    char path[BATCH_ENDED_PATH_BYTES];
    CHECK(batch_ended_path(BATCH_ENDED_STEM, HeapAddress(0x2abc0010), path, sizeof path) > 0);
    CHECK_EQUAL(std::string("/dev_hdd0/tmp/csu/batch_ended_2abc0010"), std::string(path));
    CHECK_EQUAL(std::size_t(0),
                batch_ended_path(BATCH_ENDED_STEM, HeapAddress(0x2abc0010), path, 20));
    CHECK(batch_ended_hand_over(HeapAddress(0x2abc0010)));
    CHECK(files.Has("/dev_hdd0/tmp/csu/batch_ended_2abc0010"));
    CHECK(!files.Has("/dev_hdd0/tmp/csu/batch_writing_2abc0010"));
    // The round that first sees it frees nothing; the next one does, once.
    CHECK(Round().empty());
    CHECK(files.Has("/dev_hdd0/tmp/csu/batch_seen_2abc0010"));
    CHECK(batch_ended_hand_over(HeapAddress(0x2abc0020)));
    CHECK(Round() == std::vector<std::uint32_t>{0x2abc0010});
    CHECK(Round() == std::vector<std::uint32_t>{0x2abc0020});
    CHECK(Round().empty());
    CHECK(!files.Has("/dev_hdd0/tmp/csu/batch_seen_2abc0010"));
    // One that does not read back as written is taken away a round after it was seen, unfreed.
    files.Put("/dev_hdd0/tmp/csu/batch_ended_2abc0030", "csut2abc00");
    CHECK(Round().empty());
    CHECK(files.Has("/dev_hdd0/tmp/csu/batch_seen_2abc0030"));
    CHECK(Round().empty());
    CHECK(!files.Has("/dev_hdd0/tmp/csu/batch_seen_2abc0030"));
    // One being written is no round's; the console's start takes every one away.
    files.Put("/dev_hdd0/tmp/csu/batch_writing_2abc0040", "csut2abc");
    CHECK(batch_ended_hand_over(HeapAddress(0x2abc0050)));
    CHECK(Round().empty());
    batch_ended_forget();
    CHECK(Round().empty());
    CHECK(!files.Has("/dev_hdd0/tmp/csu/batch_writing_2abc0040"));
    CHECK(!files.Has("/dev_hdd0/tmp/csu/batch_seen_2abc0050"));
    CHECK(files.LeftNothing());
}

TEST(ARoundsListingTakesOnlySeenAndEndedFilesWhosePathFitsInTheFoldersOrder)
{
    batch_ended_listing listing;
    batch_ended_listing_clear(&listing);
    CHECK(batch_ended_listing_note(&listing, "batch_ended_2abc0010"));
    CHECK(batch_ended_listing_note(&listing, "batch_seen_2abc0020"));
    CHECK(batch_ended_listing_note(&listing, "batch_ended_2abc0030"));
    // Being written, another file, a name whose path would not fit.
    CHECK(!batch_ended_listing_note(&listing, "batch_writing_2abc0040"));
    CHECK(!batch_ended_listing_note(&listing, "launch"));
    const std::string tooLong = "batch_ended_" + std::string(BATCH_ENDED_NAME_BYTES, '0');
    CHECK(!batch_ended_listing_note(&listing, tooLong.c_str()));
    // The longest name that fits, with the folder, in a path of BATCH_ENDED_PATH_BYTES.
    const std::string longest = "batch_seen_" + std::string(BATCH_ENDED_NAME_BYTES - 12, '0');
    CHECK_EQUAL(std::size_t(BATCH_ENDED_PATH_BYTES - 1), longest.size() + sizeof CSU_TMP_DIR - 1);
    CHECK(batch_ended_listing_note(&listing, longest.c_str()));
    CHECK_EQUAL(2, int(listing.seen.count));
    CHECK_EQUAL(2, int(listing.ended.count));
    CHECK_EQUAL(std::string("batch_ended_2abc0010"), std::string(listing.ended.names[0]));
    CHECK_EQUAL(std::string("batch_ended_2abc0030"), std::string(listing.ended.names[1]));
    CHECK_EQUAL(std::string("batch_seen_2abc0020"), std::string(listing.seen.names[0]));
    CHECK_EQUAL(longest, std::string(listing.seen.names[1]));
    CHECK(!listing.seen.left_out && !listing.ended.left_out);
    // Beyond the list's room a name is left out, and the list says so.
    for (int i = 0; i < BATCH_ENDED_LISTED_MAX; ++i)
    {
        CHECK(batch_ended_listing_note(&listing, "batch_ended_2abc0050"));
    }
    CHECK_EQUAL(BATCH_ENDED_LISTED_MAX, int(listing.ended.count));
    CHECK(listing.ended.left_out && !listing.seen.left_out);
}

TEST(EndedFlowsBeyondTheListsRoomAreFreedAsFromTwoWholePasses)
{
    const ConsoleFiles files;
    const int flows = BATCH_ENDED_LISTED_MAX + 2;
    for (int i = 0; i < flows; ++i)
    {
        CHECK(batch_ended_hand_over(HeapAddress(0x2abc0010 + 0x10 * std::uint32_t(i))));
    }
    // Each round passes over the folder once, and over a stem again only for what its list left
    // out: every flow is marked in the first round and freed in the second.
    CHECK(Round().empty());
    for (int i = 0; i < flows; ++i)
    {
        char seen[BATCH_ENDED_PATH_BYTES];
        CHECK(batch_ended_path(BATCH_ENDED_SEEN_STEM,
                               HeapAddress(0x2abc0010 + 0x10 * std::uint32_t(i)), seen,
                               sizeof seen) > 0);
        CHECK(files.Has(seen));
    }
    CHECK_EQUAL(std::size_t(flows), Round().size());
    CHECK(Round().empty());
    CHECK(files.LeftNothing());
}

TEST(AnEndedFlowWhoseFileStaysIsFreedOnceItGoes)
{
    const ConsoleFiles files;
    const int flows = BATCH_ENDED_LISTED_MAX + 2;
    for (int i = 0; i < flows; ++i)
    {
        CHECK(batch_ended_hand_over(HeapAddress(0x2abc0010 + 0x10 * std::uint32_t(i))));
    }
    CHECK(Round().empty());
    // The listed files stay, so the pass over the folder for those the list left out finds them
    // too: none is freed while its file is there, and none twice.
    fake_fs_fail_unlinks("/dev_hdd0/tmp/csu/" BATCH_ENDED_SEEN_STEM);
    CHECK(Round().empty());
    fake_fs_fail_unlinks(NULL);
    std::vector<std::uint32_t> freed = Round();
    std::sort(freed.begin(), freed.end());
    CHECK_EQUAL(std::size_t(flows), freed.size());
    CHECK(std::adjacent_find(freed.begin(), freed.end()) == freed.end());
    CHECK(files.LeftNothing());
}

TEST(AListedRoundFreesWhatTheLookFoundAndMarksOnlyWhatEndedBeforeIt)
{
    const ConsoleFiles files;
    CHECK(batch_ended_hand_over(HeapAddress(0x2abc0010)));
    CHECK(Round().empty());
    // The look at the folder, then a flow that ends after it: the round frees and marks only
    // what the look found; the next round marks the later one.
    batch_ended_listing listing;
    batch_ended_listing_clear(&listing);
    CHECK(batch_ended_listing_note(&listing, "batch_seen_2abc0010"));
    CHECK(batch_ended_hand_over(HeapAddress(0x2abc0020)));
    Freed().clear();
    batch_ended_round_listed(&listing, 64, RecordFree);
    CHECK(Freed() == std::vector<std::uint32_t>{0x2abc0010});
    CHECK(files.Has("/dev_hdd0/tmp/csu/batch_ended_2abc0020"));
    CHECK(Round().empty());
    CHECK(Round() == std::vector<std::uint32_t>{0x2abc0020});
    CHECK(files.LeftNothing());
}

TEST(ThePluginsFilesAreInTheAppsOwnTmpFolder)
{
    const std::string folder = "/dev_hdd0/tmp/csu/";
    CHECK_EQUAL(folder, std::string(CSU_TMP_DIR));
    const std::vector<std::pair<const char *, const char *>> files{
        {CSU_MENU_TARGET, "menu_target"},
        {CSU_MENU_RELEASE, "menu_release"},
        {CSU_XMB_STATE, "xmb_state"},
        {CSU_DIALOG_OPEN, "dialog_open"},
        {CSU_LOG_FILE, "menu.log"},
        {CSU_MENU_REFOCUS, "menu_refocus"},
        {CSU_LAUNCH_REQUEST, "launch"},
        {CSU_UNINSTALL_REQUEST, "uninstall"},
        {CSU_LAUNCHER_STATE, "launcher_state"}};
    for (const auto &file : files)
    {
        CHECK_EQUAL(folder + file.second, std::string(file.first));
    }
}

TEST(TheLauncherMakesTheTmpFolderAndKeepsOneThatIsThere)
{
    const ConsoleFiles files;
    std::filesystem::remove_all(files.root + kTmp);
    CHECK(csu_make_directory(CSU_TMP_DIR));
    CHECK(std::filesystem::is_directory(files.root + kTmp));
    CHECK(csu_write_file(CSU_LAUNCH_REQUEST, "launch"));
    CHECK(csu_make_directory(CSU_TMP_DIR));
    CHECK_EQUAL(std::string("launch"), files.Get(CSU_LAUNCH_REQUEST));
    // Only a folder's path, with its slash, is taken.
    CHECK(!csu_make_directory(CSU_TMP_ROOT));
    CHECK(!csu_make_directory(""));
    CHECK(files.LeftNothing());
}

TEST(WithoutTheTmpFolderAPluginsWriteFailsAsAnyOther)
{
    const ConsoleFiles files;
    std::filesystem::remove_all(files.root + kTmp);
    CHECK(!csu_write_file(CSU_MENU_TARGET, "row"));
    CHECK(!csu_append_line(CSU_REGISTER_REQUEST, "save"));
    CHECK(!heap_address_file_write(CSU_LAUNCHER_STATE, HeapAddress(0x2abc0010)));
    CHECK(!batch_ended_hand_over(HeapAddress(0x2abc0010)));
    CHECK(csu_remove_file(CSU_MENU_TARGET));
    CHECK(!csu_file_exists(CSU_TMP_ROOT));
    CHECK(files.LeftNothing());
}

TEST(TheUninstalledLauncherTakesTheTmpFolderAwayAndNothingBeside)
{
    const ConsoleFiles files;
    files.Put(CSU_LAUNCH_REQUEST, "launch");
    files.Put(CSU_LOG_FILE, "log");
    files.Put("/dev_hdd0/tmp/csu_launch", "");
    files.Put("/dev_hdd0/tmp/wm_request", "");
    CHECK(csu_remove_directory(CSU_TMP_DIR));
    CHECK(!files.Has(CSU_TMP_ROOT));
    CHECK(files.Has("/dev_hdd0/tmp/csu_launch"));
    CHECK(files.Has("/dev_hdd0/tmp/wm_request"));
    // Gone already, as the app took it, it is no failure.
    CHECK(csu_remove_directory(CSU_TMP_DIR));
    // A folder in it is no file of the plugins': it stays, and so does the folder.
    std::filesystem::create_directories(files.root + CSU_TMP_DIR "folder");
    files.Put(CSU_NOTIFY_REQUEST, "notice");
    CHECK(!csu_remove_directory(CSU_TMP_DIR));
    CHECK(!files.Has(CSU_NOTIFY_REQUEST));
    CHECK(files.Has(CSU_TMP_DIR "folder"));
    CHECK(files.LeftNothing());
}

TEST(CopyAndDeleteAreOfferedOnlyForANameASaveFolderCanHave)
{
    const ConsoleFiles files;
    CHECK_EQUAL(3, LowerRows(Record("S", "BLES00001-SAVE", "BLES00001")));
    CHECK_EQUAL(
        3, LowerRows(Record("S", std::string("BLES00001-") + std::string(21, 'A'), "BLES00001")));
    // Only Information for a save of the cloud no save folder can have.
    CHECK_EQUAL(1, LowerRows(Record("S", "BLES00001-lower", "BLES00001")));
    CHECK_EQUAL(
        1, LowerRows(Record("S", std::string("BLES00001-") + std::string(22, 'A'), "BLES00001")));
    CHECK_EQUAL(1, LowerRows(Record("S", "BLES00001\\\\X", "BLES00001")));
    CHECK_EQUAL(1, LowerRows(Record("S", std::string(200, 'A'), "AAAAAAAAA")));
    // A game's row by its ID.
    CHECK_EQUAL(3, LowerRows("G\tg\tBLES00001\tGame\tinfo\t1\n"));
    CHECK_EQUAL(1, LowerRows("G\tg\t../SYS\tGame\tinfo\t1\n"));
    CHECK(files.LeftNothing());
}

TEST(BatchesNeverTakeASaveNoSaveFolderCanHave)
{
    const ConsoleFiles files;
    files.Put(kRows, Record("S", "BLES00001-A", "BLES00001") +
                         Record("S", "BLES00001-lower", "BLES00001") +
                         Record("S", "BLES00001-B", "BLES00001"));
    save_batch *game = save_batch_of_game("BLES00001");
    CHECK(game != nullptr && game->count == 2 &&
          std::strcmp(game->saves[1].name, "BLES00001-B") == 0);
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    CHECK(save_batch_of_save("BLES00001-lower") == nullptr);
    files.Put(kRows, Record("S", "BLES00002-lower", "BLES00002"));
    CHECK(save_batch_of_game("BLES00002") == nullptr);
    CHECK(files.LeftNothing());
}

TEST(ASaveRecordWithoutItsIconHasTheSaveMenusRows)
{
    const ConsoleFiles files;
    const std::string record = RecordWithoutIcon("BLES00001-SAVE", "BLES00001");

    const int rows = LowerRows(record);

    CHECK_EQUAL(3, rows);
}

TEST(ASaveRecordWithoutItsIconIsFoundByItsRowsTexts)
{
    const ConsoleFiles files;
    files.Put(kRows, RecordWithoutIcon("BLES00001-A", "BLES00001"));

    char *found = row_index_find(kRows, "Game", "01/11/2026  1 KB", nullptr);

    CHECK(found != nullptr && std::string(found).find("\tBLES00001-A\t") != std::string::npos);
    if (found != nullptr)
    {
        vsh_delete(found);
    }
    CHECK(files.LeftNothing());
}

TEST(ASaveRecordWithoutItsIconIsBatchedWithAnIconNotKnown)
{
    const ConsoleFiles files;
    files.Put(kRows, RecordWithoutIcon("BLES00001-A", "BLES00001") +
                         Record("S", "BLES00001-B", "BLES00001"));

    save_batch *game = save_batch_of_game("BLES00001");

    CHECK(game != nullptr && game->count == 2 && std::string(game->saves[0].icon).empty() &&
          std::string(game->saves[1].icon) == "tex_album_icon");
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    CHECK(files.LeftNothing());
}

TEST(RowIndexLineTooLongIsSkippedAndAnEmptyKindIsNoRecord)
{
    const ConsoleFiles files;
    const std::string tooLong = "S\tk\t" + std::string(5000, 'X') + "\n";
    files.Put(kRows, tooLong + Record("S", "BLES00001-A", "BLES00001") + "\t\t\t\n" + "\n" +
                         Record("", "BLES00001-C", "BLES00001") + tooLong +
                         Record("S", "BLES00001-B", "BLES00001"));
    save_batch *game = save_batch_of_game("BLES00001");
    CHECK(game != nullptr && game->count == 2);
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    char *found = row_index_find(kRows, "Game", "01/11/2026  1 KB", nullptr);
    // The two saves alike: no one row.
    CHECK(found == nullptr);
    files.Put(kRows, tooLong + "G\tg\tBLES00001\tOne\tOne info\t1\n");
    found = row_index_find(kRows, "One", "One info", nullptr);
    CHECK(found != nullptr);
    if (found != nullptr)
    {
        vsh_delete(found);
    }
    // A view whose line is too long to read may hide a name its list shows: refused.
    files.Put(kRows, Record("S", "BLES00001-A", "BLES00001"));
    files.Put(std::string(kLists) + "SELECT_D.XML",
              "\t<View id=\"csu_select_d\">\n"
              "<Pair key=\"Ps3SaveData:Common.fileName\"><String>BLES00001-A</String></Pair>\n" +
                  std::string(5000, ' ') + "\n\t</View>\n");
    CHECK(save_batch_of_view("csu_select_d") == nullptr);
    CHECK(files.LeftNothing());
}

TEST(FocusedSavesTextsAreReadOnceUntilAnotherSaveIsFocused)
{
    const ConsoleFiles files;
    files.Put(kRows,
              Record("S", "BLES00001-A", "BLES00001") + Record("S", "BLES00001-B", "BLES00001"));
    select_row_texts *kept = nullptr;
    const auto reads = [](const std::function<void()> &focus)
    {
        const int before = fake_fs_opens();
        focus();
        return fake_fs_opens() - before;
    };
    const select_row_texts *texts = nullptr;
    CHECK_EQUAL(1, reads([&] { texts = select_row_texts_of(&kept, "BLES00001-A"); }));
    CHECK(texts != nullptr && std::string(texts->subtitle) == "Sub" &&
          std::string(texts->detail) == "Detail" && std::string(texts->name) == "BLES00001-A");
    // The focus back on the same row, as after the panel, a question or the chooser: no read.
    CHECK_EQUAL(0, reads([&] { texts = select_row_texts_of(&kept, "BLES00001-A"); }));
    CHECK_EQUAL(0, reads([&] { texts = select_row_texts_of(&kept, "BLES00001-A"); }));
    // Another row reads, and only its texts are kept.
    CHECK_EQUAL(1, reads([&] { texts = select_row_texts_of(&kept, "BLES00001-B"); }));
    CHECK(texts != nullptr && std::string(texts->name) == "BLES00001-B");
    CHECK_EQUAL(1, fake_heap_blocks());
    CHECK_EQUAL(1, reads([&] { texts = select_row_texts_of(&kept, "BLES00001-A"); }));
    // A save the index lacks: nothing shown, the kept texts stay.
    CHECK_EQUAL(1, reads([&] { texts = select_row_texts_of(&kept, "BLES00001-C"); }));
    CHECK(texts == nullptr && kept != nullptr && std::string(kept->name) == "BLES00001-A");
    select_row_texts_free(&kept);
    CHECK(kept == nullptr);
    CHECK(files.LeftNothing());
}

TEST(SelectionViewOfAGameIsNamedOnlyForAnIdASaveFolderNameStartsWith)
{
    char view[SAVE_BATCH_VIEW_BYTES];
    CHECK_EQUAL(std::size_t(12), save_batch_view_id('d', nullptr, view, sizeof view));
    CHECK_EQUAL(std::string("csu_select_d"), std::string(view));
    const std::string longest(SAVE_FOLDER_NAME_MAX, 'A');
    CHECK_EQUAL(sizeof view - 1, save_batch_view_id('t', longest.c_str(), view, sizeof view));
    CHECK_EQUAL("csu_select_t_" + longest, std::string(view));
    // Its file and its list's address fit their buffers.
    char file[SAVE_BATCH_VIEW_FILE_BYTES];
    CHECK_EQUAL(sizeof file - 1, save_batch_view_file(view, file, sizeof file));
    // An ID no save folder name starts with, one too long, or no room: no view at all.
    CHECK_EQUAL(std::size_t(0), save_batch_view_id('t', "../SYS", view, sizeof view));
    CHECK_EQUAL(std::size_t(0),
                save_batch_view_id('t', (longest + "A").c_str(), view, sizeof view));
    CHECK_EQUAL(std::size_t(0), save_batch_view_id('t', "", view, sizeof view));
    CHECK_EQUAL(std::size_t(0), save_batch_view_id('t', "BLES00001", view, 20));
}

TEST(TheSavesInTheCloudRowOffersInformationAlone)
{
    const ConsoleFiles files;
    const std::string cloud = "C\tcsu_cloud\t\t\t11.8 GB / 15 GB\n";
    menu_head head;
    CHECK(menu_target_write(MENU_PLACE_CLOUD, xmb_view{'d', 't'}, TEST_USER_LISTS, cloud.c_str()) &&
          menu_target_peek(&head) && head.kind == ROW_INDEX_RECORD_CLOUD);
    CHECK_EQUAL(0, menu_row_count(&head, MENU_LIST_UPPER));
    CHECK_EQUAL(1, menu_row_count(&head, MENU_LIST_LOWER));
    CHECK(menu_row_at(&head, MENU_LIST_LOWER, 0).action == MENU_ACTION_INFO);
    menu_target target;
    CHECK(menu_target_read(&target));
    CHECK_EQUAL(std::string("11.8 GB / 15 GB"),
                std::string(menu_target_field(&target, ROW_INDEX_RECORD_FIELD_INFO)));
    menu_target_free(&target);
    CHECK(files.LeftNothing());
}

TEST(GroupContentIsOfferedOnlyWhereTheSavesInTheCloudAreListed)
{
    const ConsoleFiles files;
    const std::string save = Record("S", "BLES00001-A", "BLES00001");
    const auto group_offered = [&](enum menu_place place)
    {
        menu_head head;
        bool offered = false;
        if (menu_target_write(place, xmb_view{'d', 't'}, TEST_USER_LISTS, save.c_str()) &&
            menu_target_peek(&head))
        {
            for (int row = 0; row < menu_row_count(&head, MENU_LIST_UPPER); ++row)
            {
                offered = offered || menu_row_at(&head, MENU_LIST_UPPER, (uint32_t)row).section ==
                                         MENU_SECTION_GROUP;
            }
        }
        return offered;
    };
    CHECK(group_offered(MENU_PLACE_CLOUD));
    // In a game's folder, as the Saved Data Utility: Sort By only.
    CHECK(!group_offered(MENU_PLACE_GAME_FOLDER));
    CHECK(!group_offered(MENU_PLACE_OTHER));
    CHECK(files.LeftNothing());
}

TEST(MenuTargetIsKnownAgainAndItsNameLooksAtOnlyThePeekedBytes)
{
    const ConsoleFiles files;
    const std::string record = Record("S", "BLES00001-A", "BLES00001");
    const xmb_view shown{'d', 't'};
    CHECK(menu_target_write(MENU_PLACE_CLOUD, shown, TEST_USER_LISTS, record.c_str()));
    CHECK(menu_target_is(MENU_PLACE_CLOUD, shown, TEST_USER_LISTS, record.c_str()));
    CHECK(!menu_target_is(MENU_PLACE_GAME_FOLDER, shown, TEST_USER_LISTS, record.c_str()));
    CHECK(!menu_target_is(MENU_PLACE_CLOUD, xmb_view{'t', 't'}, TEST_USER_LISTS, record.c_str()));
    CHECK(!menu_target_is(MENU_PLACE_CLOUD, shown, TEST_USER_LISTS,
                          Record("S", "BLES00001-B", "BLES00001").c_str()));
    menu_head head;
    CHECK(menu_target_peek(&head) && head.acts && head.kind == 'S' &&
          head.place == MENU_PLACE_CLOUD);
    // A key so long that the name is past what peek reads: no actions rather than a guess.
    const std::string longKey = "S\t" + std::string(150, 'k') + "\tBLES00001-A\tGame\tinfo\tSub" +
                                "\t01/11/2026\t1 KB\tDetail\tBLES00001\ttex_album_icon";
    CHECK(menu_target_write(MENU_PLACE_CLOUD, shown, TEST_USER_LISTS, longKey.c_str()));
    CHECK(menu_target_peek(&head) && !head.acts);
    CHECK_EQUAL(1, menu_row_count(&head, MENU_LIST_LOWER));
    // Gone: neither the same nor peeked.
    std::remove((files.root + CSU_MENU_TARGET).c_str());
    CHECK(!menu_target_is(MENU_PLACE_CLOUD, shown, TEST_USER_LISTS, longKey.c_str()) &&
          !menu_target_peek(&head));
    CHECK(files.LeftNothing());
}

TEST(FocusSettlesOnceAfterItRestsAndMovesWhenItsPlaceChanges)
{
    focus_settle focus = {{nullptr, nullptr, 0, 0}, 0, 0};
    const int list = 0;
    const int other_list = 0;
    const int first = 1;
    const int second = 2;
    const uint64_t wait = 500000;
    const focus_place none = {nullptr, nullptr, 0, 0};
    const focus_place row = {&list, &first, 3, 10};
    CHECK_EQUAL(int(FOCUS_SAME), int(focus_settle_step(&focus, &none, 0, wait)));
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &row, 1000, wait)));
    CHECK_EQUAL(int(FOCUS_SAME), int(focus_settle_step(&focus, &row, 500999, wait)));
    CHECK_EQUAL(int(FOCUS_SETTLED), int(focus_settle_step(&focus, &row, 501000, wait)));
    // Once per place, however long it rests.
    CHECK_EQUAL(int(FOCUS_SAME), int(focus_settle_step(&focus, &row, 9000000, wait)));
    // The same widget for another row, a list that got rows, another list: each another place.
    const focus_place reused = {&list, &first, 4, 10};
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &reused, 9000001, wait)));
    const focus_place grown = {&list, &first, 4, 11};
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &grown, 9000002, wait)));
    const focus_place elsewhere = {&other_list, &first, 4, 11};
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &elsewhere, 9000003, wait)));
    const focus_place next = {&other_list, &second, 4, 11};
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &next, 9000004, wait)));
    // None, then the same place again, starts the wait anew.
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &none, 9000005, wait)));
    CHECK_EQUAL(int(FOCUS_SAME), int(focus_settle_step(&focus, &none, 99000000, wait)));
    CHECK_EQUAL(int(FOCUS_MOVED), int(focus_settle_step(&focus, &next, 99000001, wait)));
    CHECK_EQUAL(int(FOCUS_SETTLED), int(focus_settle_step(&focus, &next, 99500001, wait)));
}

namespace
{
/** A PARAM.SFO as a game writes one, with the keys the plugin reads and one it does not. */
std::string Sfo(const std::string &title, uint32_t attribute)
{
    struct Entry
    {
        std::string key;
        uint16_t format;
        std::string value;
    };
    std::string attributeValue(4, '\0');
    for (int i = 0; i < 4; ++i)
    {
        attributeValue[i] = static_cast<char>(attribute >> (8 * i));
    }
    const std::vector<Entry> entries{{"ATTRIBUTE", 0x0404, attributeValue},
                                     {"SUB_TITLE", 0x0204, std::string("Slot") + '\0'},
                                     {"TITLE", 0x0204, title + '\0'}};
    std::string index;
    std::string keys;
    std::string values;
    const auto little = [](uint32_t value, int bytes)
    {
        std::string out;
        for (int i = 0; i < bytes; ++i)
        {
            out += static_cast<char>(value >> (8 * i));
        }
        return out;
    };
    for (const Entry &entry : entries)
    {
        index += little(static_cast<uint32_t>(keys.size()), 2) + little(entry.format, 2) +
                 little(static_cast<uint32_t>(entry.value.size()), 4) +
                 little(static_cast<uint32_t>(entry.value.size()), 4) +
                 little(static_cast<uint32_t>(values.size()), 4);
        keys += entry.key + '\0';
        values += entry.value;
    }
    const uint32_t keysAt = static_cast<uint32_t>(20 + index.size());
    return std::string("\0PSF", 4) + little(0x101, 4) + little(keysAt, 4) +
           little(static_cast<uint32_t>(keysAt + keys.size()), 4) +
           little(static_cast<uint32_t>(entries.size()), 4) + index + keys + values;
}

/** A save folder of the user's savedata with its PARAM.SFO and a data file. */
void PutSave(const ConsoleFiles &files, const std::string &savedata, const std::string &name,
             const std::string &sfo, std::size_t dataBytes)
{
    std::filesystem::create_directories(files.root + savedata + "/" + name);
    if (!sfo.empty())
    {
        files.Put(savedata + "/" + name + "/PARAM.SFO", sfo);
    }
    files.Put(savedata + "/" + name + "/DATA.BIN", std::string(dataBytes, 'd'));
}

/** A save of a batch by its name; null when the batch has none. */
const batch_save *Find(const save_batch *batch, const std::string &name)
{
    const uint32_t at = save_batch_index(batch, name.c_str());
    return at < batch->count ? &batch->saves[at] : nullptr;
}
} // namespace

TEST(UsersSavesAreTheirSaveFoldersByNameAloneNoneLocked)
{
    const ConsoleFiles files;
    const std::string savedata = TEST_USER_SAVEDATA;
    const std::string open = Sfo("Game One", 0);
    PutSave(files, savedata, "BLES00001-OPEN", open, 2048);
    PutSave(files, savedata, "BLES00001-LOCKED", Sfo("Game One", 1), 1);
    // Every save folder is a save, as the system lists them. A folder of a name no save folder can
    // have is no save, nor is a file.
    PutSave(files, savedata, "BLES00001-NOSFO", "", 1);
    PutSave(files, savedata, "BLES00001-BADSFO", "not a PARAM.SFO", 1);
    PutSave(files, savedata, "bles00001-lower", open, 1);
    files.Put(savedata + "/LOOSE.BIN", "x");
    files.Put(savedata + "/BLES00001-FILE", "x");
    save_batch *batch = local_saves_of(savedata.c_str());
    CHECK(batch != nullptr && batch->count == 4);
    const batch_save *unlocked = batch != nullptr ? Find(batch, "BLES00001-OPEN") : nullptr;
    // No save folder is read: a save's size, title and whether it can be copied are its row's or
    // the system's database's (select_page.c), however its files are.
    for (const char *unread :
         {"BLES00001-OPEN", "BLES00001-LOCKED", "BLES00001-NOSFO", "BLES00001-BADSFO"})
    {
        const batch_save *save = batch != nullptr ? Find(batch, unread) : nullptr;
        CHECK(save != nullptr && !save->locked && !save->selected && save->unseen &&
              save->kilobytes == 0 && std::string(save->title).empty() &&
              std::string(save->updated).empty() && std::string(save->size).empty());
    }
    // A save's date comes from its row, once the list made it; until then it has none.
    local_saves_set_date(batch, save_batch_index(batch, "BLES00001-OPEN"), "27/11/2026 8:40");
    CHECK(unlocked != nullptr && std::string(unlocked->updated) == "27/11/2026 8:40" &&
          std::string(unlocked->name) == "BLES00001-OPEN");
    local_saves_set_date(batch, save_batch_index(batch, "BLES00001-OPEN"),
                         std::string(LOCAL_SAVES_DATE_BYTES + 10, '9').c_str());
    CHECK(unlocked != nullptr &&
          std::string(unlocked->updated).size() == LOCAL_SAVES_DATE_BYTES - 1 &&
          std::string(unlocked->name) == "BLES00001-OPEN");
    // Select All leaves out a save the selection list has not shown yet, as it may leave one out.
    uint32_t kilobytes = 0;
    save_batch_select_all(batch, 1);
    CHECK(save_batch_selected(batch, &kilobytes) == 0 && kilobytes == 0);
    for (uint32_t i = 0; batch != nullptr && i < batch->count; ++i)
    {
        batch->saves[i].unseen = 0;
    }
    save_batch_select_all(batch, 1);
    CHECK(save_batch_selected(batch, &kilobytes) == 4);
    save_batch_free(batch);
    CHECK(local_saves_of("/dev_hdd0/home/00000009/savedata") == nullptr);
    std::filesystem::create_directories(files.root + "/dev_hdd0/home/00000002/savedata");
    CHECK(local_saves_of("/dev_hdd0/home/00000002/savedata") == nullptr);
    CHECK(files.LeftNothing());
}

TEST(TheTitleOfTheSaveAPageShowsIsReadFromItsParamSfoAlone)
{
    const ConsoleFiles files;
    const std::string usb = "/dev_usb000/PS3/SAVEDATA";
    PutSave(files, usb, "BLES00001-OPEN", Sfo("Game One", 0), 2048);
    PutSave(files, usb, "BLES00001-BADSFO", "not a PARAM.SFO", 1);
    char title[SFO_TITLE_MAX + 1] = "x";
    CHECK_EQUAL(std::size_t(8),
                local_saves_title_of(usb.c_str(), "BLES00001-OPEN", title, sizeof title));
    CHECK_EQUAL(std::string("Game One"), std::string(title));
    // A short room cuts it.
    CHECK_EQUAL(std::size_t(3), local_saves_title_of(usb.c_str(), "BLES00001-OPEN", title, 4));
    CHECK_EQUAL(std::string("Gam"), std::string(title));
    for (const char *none : {"BLES00001-BADSFO", "BLES00001-NONE", "../BLES00001-OPEN"})
    {
        title[0] = 'x';
        CHECK_EQUAL(std::size_t(0), local_saves_title_of(usb.c_str(), none, title, sizeof title));
        CHECK(title[0] == 0);
    }
    CHECK(files.LeftNothing());
}

TEST(SaveSizeIsCountedAFileAtATimeInWholeKilobytesAsTheSystemShowsIt)
{
    CHECK_EQUAL(0u, local_saves_file_kilobytes(0));
    CHECK_EQUAL(1u, local_saves_file_kilobytes(1));
    CHECK_EQUAL(1u, local_saves_file_kilobytes(1024));
    CHECK_EQUAL(2u, local_saves_file_kilobytes(1025));
    // A test save the system's row showed as 51 KB.
    CHECK_EQUAL(51u, local_saves_file_kilobytes(2740) + local_saves_file_kilobytes(32768) +
                         local_saves_file_kilobytes(13381) + local_saves_file_kilobytes(2048));
}

TEST(ParamSfoAttributeAndTitleAreReadOnlyFromAWholeParamSfo)
{
    const std::string sfo = Sfo("Game One", 3);
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(sfo.data());
    char title[SFO_TITLE_MAX + 1];
    CHECK(sfo_locked(bytes, sfo.size()));
    CHECK_EQUAL(std::size_t(8), sfo_title(bytes, sfo.size(), title, sizeof title));
    CHECK_EQUAL(std::string("Game One"), std::string(title));
    CHECK(!sfo_locked(reinterpret_cast<const uint8_t *>(Sfo("A", 2).data()), 30));
    CHECK(!sfo_locked(reinterpret_cast<const uint8_t *>("PSF\0"), 4));
    CHECK_EQUAL(std::size_t(3), sfo_title(bytes, sfo.size(), title, 4));
}

TEST(ParamSfoCutShortHasOnlyTheValuesWhollyWithinItsBytes)
{
    const std::string sfo = Sfo("Game One", 3);
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(sfo.data());
    // Its values end in the attribute's 4 bytes, then "Slot" and "Game One", each with its NUL.
    const std::size_t attributeEnd = sfo.size() - 5 - 9;

    for (std::size_t cut = 0; cut < sfo.size(); ++cut)
    {
        char title[SFO_TITLE_MAX + 1] = "x";
        const int locked = sfo_locked(bytes, cut);
        const std::size_t length = sfo_title(bytes, cut, title, sizeof title);

        CHECK_EQUAL(cut >= attributeEnd, locked != 0);
        CHECK(length == 0 && title[0] == '\0');
    }
}

TEST(OnlyAWholeHeaderWithItsMagicIsAParamSfo)
{
    const std::string sfo = Sfo("Game One", 0);
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(sfo.data());

    CHECK(sfo_is_param_sfo(bytes, 20));
    CHECK(!sfo_is_param_sfo(bytes, 19));
    CHECK(!sfo_is_param_sfo(reinterpret_cast<const uint8_t *>("not a PARAM.SFO at all"), 22));
}

TEST(ASaveOfTheConsolesOwnIsTheTargetOfACopyNoRowIndexLists)
{
    // The hook names the save in the target: no row index line is one, nor does the menu offer
    // rows of its own for it.
    CHECK(row_index_record_kind_known(ROW_INDEX_RECORD_LOCAL) && !row_index_record_kind_known('U'));
    CHECK(!row_index_record_found_by_key(ROW_INDEX_RECORD_LOCAL));
    CHECK(row_index_record_valid(ROW_INDEX_RECORD_LOCAL, ROW_INDEX_RECORD_LOCAL_FIELDS) &&
          !row_index_record_valid(ROW_INDEX_RECORD_LOCAL, ROW_INDEX_RECORD_LOCAL_FIELDS - 1));
    const menu_head head = {MENU_PLACE_OTHER, {'-', '-'}, ROW_INDEX_RECORD_LOCAL, 1};
    CHECK(menu_row_count(&head, MENU_LIST_LOWER) == 0 &&
          menu_row_count(&head, MENU_LIST_UPPER) == 0);
}

TEST(SavedDataUtilityMenuHidesTheDeletesAndKeepsTheRestInTheirOrder)
{
    const sdu_menu_row deleteMultiple{0xc, 0x2a8834};
    const sdu_menu_row copyMultiple{0xb, 0x2a7f84};
    const sdu_menu_row sort{0x3, 0x2a836c};
    const sdu_menu_row group{0x8, 0x2a854c};
    const sdu_menu_row copy{0x0, 0x2a7f7c};
    const sdu_menu_row remove{0x1, 0x2a883c};
    const sdu_menu_row information{0x2, 0x2a8514};
    int shown[SDU_MENU_ROWS_MAX];
    // The user's saves: Copy Multiple, Sort By and Group Content above; Copy and Information below.
    const sdu_menu_row upper[] = {deleteMultiple, copyMultiple, sort, group};
    CHECK_EQUAL(3, sdu_menu_shown(upper, 4, shown));
    CHECK(shown[0] == 1 && shown[1] == 2 && shown[2] == 3);
    CHECK(sdu_menu_role(&upper[1]) == SDU_MENU_COPY_MULTIPLE &&
          sdu_menu_role(&upper[2]) == SDU_MENU_SYSTEM);
    CHECK(sdu_menu_has_arrow(&sort) && sdu_menu_has_arrow(&group) && !sdu_menu_has_arrow(&copy));
    // The default row: a hidden one gives way to the next one that shows; none stays none.
    CHECK(sdu_menu_default_place(shown, 3, 0) == 0 && sdu_menu_default_place(shown, 3, 3) == 2);
    CHECK(sdu_menu_default_place(shown, 3, 9) == 2 && sdu_menu_default_place(shown, 3, -1) == -1);
    CHECK(sdu_menu_default_place(shown, 0, 0) == -1);
    const sdu_menu_row lower[] = {copy, remove, information};
    CHECK_EQUAL(2, sdu_menu_shown(lower, 3, shown));
    CHECK(shown[0] == 0 && shown[1] == 2 && sdu_menu_role(&lower[0]) == SDU_MENU_COPY);
    // A USB device's saves: only Copy Multiple is left above.
    CHECK_EQUAL(1, sdu_menu_shown(upper, 2, shown));
    CHECK(shown[0] == 1);
    // A row not traced, as the same id with another action, or more rows than traced: the system's
    // own menu shows.
    const sdu_menu_row other{0x0, 0x2a7f84};
    const sdu_menu_row odd[] = {copy, other};
    CHECK_EQUAL(-1, sdu_menu_shown(odd, 2, shown));
    const sdu_menu_row many[SDU_MENU_ROWS_MAX + 1] = {};
    CHECK_EQUAL(-1, sdu_menu_shown(many, SDU_MENU_ROWS_MAX + 1, shown));
    CHECK_EQUAL(0, sdu_menu_shown(upper, 0, shown));
}

TEST(TheAppsCopiesShowNoPlayStationPlusMark)
{
    const sdu_menu_row copy{0x0, 0x2a7f7c};
    const sdu_menu_row copyMultiple{0xb, 0x2a7f84};
    const sdu_menu_row sort{0x3, 0x2a836c};
    // The table's copies of the user's saves end in the PlayStation Plus mark; the app's copies
    // take the system's plain texts, as a USB device's saves have them.
    CHECK_EQUAL(std::string("msg_copy"),
                std::string(sdu_menu_label(&copy, "msg_copy_psplus_with_icon")));
    CHECK_EQUAL(std::string("msg_copy_plural"),
                std::string(sdu_menu_label(&copyMultiple, "msg_copy_plural_psplus_with_icon")));
    CHECK_EQUAL(std::string("msg_copy"), std::string(sdu_menu_label(&copy, "msg_copy")));
    // The system's own rows keep the table's texts.
    CHECK_EQUAL(std::string("msg_sort"), std::string(sdu_menu_label(&sort, "msg_sort")));
}

TEST(TheAppsLocalStorageIsToldFromTheSystemsSavedDataUtilityByItsLists)
{
    CHECK(sdu_menu_list_of("xmb://localhost" CSU_FOLDER_LIST) == SDU_MENU_LIST_INSTANCE);
    // The Saved Data Utility's own Online Storage is one of its lists, as its queries are.
    CHECK(sdu_menu_list_of("xmb://localhost/%flash/xmb/category_game.xml#seg_sdplus") ==
          SDU_MENU_LIST_QUERY);
    CHECK(sdu_menu_list_of("xcb://localhost/query?limit=2048&ssort=root.sort_selected."
                           "savedata_ps3_all") == SDU_MENU_LIST_QUERY);
    // The Game column's own list, above the system's Saved Data Utility, and the app's others.
    CHECK(sdu_menu_list_of("xmb://localhost/%flash/xmb/category_game.xml#root") ==
          SDU_MENU_LIST_OTHER);
    CHECK(sdu_menu_list_of(
              (std::string("xmb://localhost") + kLists + "MENU.XML#csu_menu_view").c_str()) ==
          SDU_MENU_LIST_OTHER);
}

TEST(ACopysTargetIsAnLRecordOfPlainFieldsOrNone)
{
    char record[160];
    const auto target = [&](enum sdu_menu_role role, const sdu_menu_save &save, std::size_t room)
    { return sdu_menu_target_record(role, &save, record, room); };
    const std::string query = "xcb://localhost/query?a=b&c";
    CHECK(target(SDU_MENU_COPY,
                 {"BLES00001-A", "/dev_usb000/PS3/SAVEDATA", query.c_str(), "SANDISK 32GB"},
                 sizeof record) > 0);
    CHECK_EQUAL(std::string("L\tc\tBLES00001-A\t/dev_usb000/PS3/SAVEDATA\t") + query +
                    "\tSANDISK 32GB",
                std::string(record));
    CHECK(target(SDU_MENU_COPY_MULTIPLE, {"BLES00001-A", TEST_USER_SAVEDATA, "", nullptr},
                 sizeof record) > 0);
    CHECK_EQUAL(std::string("L\tm\tBLES00001-A\t/dev_hdd0/home/00000001/savedata\t\t"),
                std::string(record));
    const char *const unplain[] = {"A\tB", "A\nB", "A\rB", "A\\B"};
    for (const char *field : unplain)
    {
        CHECK_EQUAL(std::size_t(0),
                    target(SDU_MENU_COPY, {field, "/f", "", nullptr}, sizeof record));
        CHECK_EQUAL(std::size_t(0),
                    target(SDU_MENU_COPY, {"A", "/f", field, nullptr}, sizeof record));
        // A device's title a record cannot hold is left out, as one not known.
        CHECK(target(SDU_MENU_COPY, {"A", "/f", "", field}, sizeof record) > 0);
        CHECK_EQUAL(std::string("L\tc\tA\t/f\t\t"), std::string(record));
    }
    CHECK_EQUAL(std::size_t(0), target(SDU_MENU_COPY, {"", "/f", "", nullptr}, sizeof record));
    CHECK_EQUAL(std::size_t(0), target(SDU_MENU_COPY, {nullptr, "/f", "", nullptr}, sizeof record));
    CHECK_EQUAL(std::size_t(0), target(SDU_MENU_COPY, {"A", "", "", nullptr}, sizeof record));
    CHECK_EQUAL(std::size_t(0),
                target(SDU_MENU_COPY, {"A", "/f", nullptr, nullptr}, sizeof record));
    CHECK_EQUAL(std::size_t(0), target(SDU_MENU_SYSTEM, {"A", "/f", "", nullptr}, sizeof record));
    // A record that does not fit is none: "L\tc\tA\t/f\t\tU" takes 11 bytes and its NUL.
    CHECK_EQUAL(std::size_t(0), target(SDU_MENU_COPY, {"A", "/f", "", "U"}, 11));
    CHECK_EQUAL(std::size_t(11), target(SDU_MENU_COPY, {"A", "/f", "", "U"}, 12));
}

TEST(ASaveFolderIsOnAUsbDeviceUnderItsNumberedFolder)
{
    CHECK(sdu_menu_on_usb("/dev_usb000/PS3/SAVEDATA"));
    CHECK(sdu_menu_on_usb("/dev_usb006/PS3/SAVEDATA"));
    // A device without its digits or its folder, another place, and none.
    CHECK(!sdu_menu_on_usb("/dev_usb/PS3/SAVEDATA"));
    CHECK(!sdu_menu_on_usb("/dev_usbX/PS3/SAVEDATA"));
    CHECK(!sdu_menu_on_usb("/dev_usb000"));
    CHECK(!sdu_menu_on_usb("/dev_usb000x/PS3/SAVEDATA"));
    CHECK(!sdu_menu_on_usb(TEST_USER_SAVEDATA));
    CHECK(!sdu_menu_on_usb(""));
    CHECK(!sdu_menu_on_usb(nullptr));
}

TEST(CopyMultipleListsTheSavesOfTheSavesListAsTheSystemHandsItOn)
{
    const destination user{DESTINATION_USER, 1, nullptr};
    const destination usb{DESTINATION_USB, 0, nullptr};
    const std::string group = "xcb://localhost/query?limit=2048&ssort=root.sort_selected."
                              "savedata_ps3_title&cond=Ap+Ps3SaveData:Common.dirPath "
                              "/dev_hdd0/home/00000001+Ae+Ps3SaveData:Common.owner %xUserId+Ae+"
                              "Ps3SaveData:Ps3SaveData.broken 0+Ap+Ps3SaveData:Common.fileName "
                              "BLES00001";
    const std::string device = "xcb://localhost/query?limit=2048&cond=Ae+Ps3SaveData:Common."
                               "dirPath /dev_usb000/PS3/SAVEDATA";
    // The list's query, a group's or a device's; without one, the system's of all the user's saves.
    CHECK_EQUAL(group, std::string(upload_query(&user, group.c_str())));
    CHECK_EQUAL(device, std::string(upload_query(&usb, device.c_str())));
    CHECK_EQUAL(std::string(SDU_USER_SAVES_QUERY), std::string(upload_query(&user, "")));
    CHECK_EQUAL(std::string(), std::string(upload_query(&usb, "")));
    // Only a game's group is a group: Select All takes its shown saves, not all the user's.
    CHECK(upload_query_is_group(group.c_str()));
    CHECK(!upload_query_is_group(SDU_USER_SAVES_QUERY));
    CHECK(!upload_query_is_group(device.c_str()));
    CHECK(!upload_query_is_group(""));
}

TEST(ASavesPlaceIsTheUsersOrAUsbDevicesSavedataFolderExactly)
{
    destination where{DESTINATION_CLOUD, 0, nullptr};
    CHECK(destination_of_savedata("/dev_hdd0/home/00000012/savedata", &where) &&
          where.kind == DESTINATION_USER && where.number == 12);
    CHECK(destination_of_savedata("/dev_usb006/PS3/SAVEDATA", &where) &&
          where.kind == DESTINATION_USB && where.number == 6);
    for (const char *other :
         {"/dev_hdd0/home/00000012/savedata/", "/dev_hdd0/home/0000012/savedata",
          "/dev_hdd0/home/00000012/savedataX", "/dev_hdd0/home/00000012/savedata/BLES00001-A",
          "/dev_usb06/PS3/SAVEDATA", "/dev_usb006/PS3/SAVEDATA/", "/dev_usb006/PS3/savedata",
          "/dev_usbabc/PS3/SAVEDATA", "/dev_hdd0/game", ""})
    {
        CHECK(!destination_of_savedata(other, &where));
    }
    CHECK(destination_usb_device("/dev_usb007", &where) && where.kind == DESTINATION_USB &&
          where.number == 7);
    for (const char *other : {"/dev_usb07", "/dev_usb007/", "/dev_usb0071", "/dev_hdd0", ""})
    {
        CHECK(!destination_usb_device(other, &where));
    }
}

TEST(ACopysSaveIsReadAloneSelectedUnlessItCannotBeCopied)
{
    const ConsoleFiles files;
    const std::string usb = "/dev_usb000/PS3/SAVEDATA";
    PutSave(files, usb, "BLES00001-OPEN", Sfo("Game One", 0), 2048);
    PutSave(files, usb, "BLES00001-LOCKED", Sfo("Game One", 1), 1);
    save_batch *open = local_saves_of_save(usb.c_str(), "BLES00001-OPEN");
    CHECK(open != nullptr && open->count == 1 && open->saves[0].selected &&
          !open->saves[0].unseen && std::string(open->saves[0].name) == "BLES00001-OPEN" &&
          std::string(open->saves[0].title) == "Game One");
    save_batch_free(open);
    save_batch *locked = local_saves_of_save(usb.c_str(), "BLES00001-LOCKED");
    CHECK(locked != nullptr && locked->count == 1 && locked->saves[0].locked &&
          !locked->saves[0].selected);
    save_batch_free(locked);
    CHECK(local_saves_of_save(usb.c_str(), "BLES00001-NONE") == nullptr);
    CHECK(local_saves_of_save("/dev_usb001/PS3/SAVEDATA", "BLES00001-OPEN") == nullptr);
    CHECK(files.LeftNothing());
}

TEST(GameFolderIconFillsTheFramesWidthFromSixteenByNineOnElseItsHeight)
{
    // 16:9 is wide: the frame's width, 188, and the height by the aspect.
    const group_icon_size sixteen_by_nine = group_icon_size_of(16.0f / 9.0f);
    CHECK_EQUAL(188.0f, sixteen_by_nine.width);
    CHECK(sixteen_by_nine.height > 105.7f && sixteen_by_nine.height < 105.8f);
    // An ICON0, 320 by 176, is wider still.
    const group_icon_size icon0 = group_icon_size_of(320.0f / 176.0f);
    CHECK_EQUAL(188.0f, icon0.width);
    CHECK(icon0.height > 103.3f && icon0.height < 103.5f);
    // Narrower images fill the height, 106.
    const group_icon_size four_by_three = group_icon_size_of(4.0f / 3.0f);
    CHECK_EQUAL(106.0f, four_by_three.height);
    CHECK(four_by_three.width > 141.3f && four_by_three.width < 141.4f);
    const group_icon_size square = group_icon_size_of(1.0f);
    CHECK_EQUAL(106.0f, square.width);
    CHECK_EQUAL(106.0f, square.height);
    // Just under 16:9 is not wide yet.
    CHECK_EQUAL(106.0f, group_icon_size_of(1.7777f).height);
}

TEST(OverwriteQuestionHasYesAndNoUnderItsTextWhereTheDialogLeftRoom)
{
    // The dialog's room span: 100 for the contents and a gap of 20 over them, middle at 10, its top
    // at 70. The buttons' row, 30 high, goes to the top, half the gap over it.
    CHECK_EQUAL(70.0f - 10.0f, overwrite_layout_buttons_y(10.0f, 120.0f, 100.0f, 30.0f) + 15.0f);
    // A room the dialog did not leave a gap over has none.
    CHECK_EQUAL(50.0f, overwrite_layout_buttons_y(0.0f, 100.0f, 100.0f, 30.0f) + 15.0f);
}

TEST(OverwriteQuestionsYesAndNoAreAtTheEndsOfTheirRowAsTheDialogPlacesThem)
{
    // Yes 80 wide, No 90, a gap of 30 between them: a row of 200.
    const float yes = overwrite_layout_button_x(200.0f, 80.0f, 1);
    const float no = overwrite_layout_button_x(200.0f, 90.0f, 0);
    CHECK_EQUAL(-100.0f, yes - 40.0f);
    CHECK_EQUAL(100.0f, no + 45.0f);
    CHECK_EQUAL(30.0f, (no - 45.0f) - (yes + 40.0f));
}

TEST(TheLauncherKeepsQuietOnlyWhileAnotherGameThanTheAppIsInFront)
{
    const char app[] = "CSUT00001";
    game_front_watch watch;
    game_front_init(&watch);
    // On the XMB no title is read.
    CHECK(!game_front_needs_title(&watch, 0));
    CHECK_EQUAL(int(GAME_FRONT_XMB), int(game_front_step(&watch, 0, nullptr, app)));
    // A game whose title ID game_plugin has not yet is taken for another one, until it has.
    CHECK(game_front_needs_title(&watch, 1));
    CHECK_EQUAL(int(GAME_FRONT_OTHER), int(game_front_step(&watch, 1, "", app)));
    CHECK_EQUAL(int(GAME_FRONT_OTHER), int(game_front_step(&watch, 1, nullptr, app)));
    CHECK_EQUAL(int(GAME_FRONT_APP), int(game_front_step(&watch, 1, "CSUT00001", app)));
    // Read once per game.
    CHECK(!game_front_needs_title(&watch, 1));
    CHECK_EQUAL(int(GAME_FRONT_APP), int(game_front_step(&watch, 1, nullptr, app)));
    // Back on the XMB, the next game is told anew.
    CHECK_EQUAL(int(GAME_FRONT_XMB), int(game_front_step(&watch, 0, nullptr, app)));
    CHECK(game_front_needs_title(&watch, 1));
    CHECK_EQUAL(int(GAME_FRONT_OTHER), int(game_front_step(&watch, 1, "NPUB31504", app)));
    CHECK_EQUAL(int(GAME_FRONT_OTHER), int(game_front_step(&watch, 1, nullptr, app)));
    // A title ID that only starts as the app's is another game's.
    CHECK_EQUAL(int(GAME_FRONT_XMB), int(game_front_step(&watch, 0, nullptr, app)));
    CHECK_EQUAL(int(GAME_FRONT_OTHER), int(game_front_step(&watch, 2, "CSUT000012", app)));
}

TEST(TheFolderRowOpensTheLoggedInUsersMenuOrTheSignedOutOneWhenTheUserHasNone)
{
    const std::string own = kLists;
    // A user with a menu: their own lists.
    CHECK_EQUAL(own, std::string(current_lists_target(own.c_str(), 1)));
    // A user with no lists, as one who never signed in or signed out: the signed-out ones.
    CHECK_EQUAL(std::string(CSU_SIGNED_OUT_DIR), current_lists_target(own.c_str(), 0));
    // No user logged in, as while the user selection shows: the signed-out ones.
    CHECK_EQUAL(std::string(CSU_SIGNED_OUT_DIR), current_lists_target("", 0));
    CHECK_EQUAL(std::string(CSU_SIGNED_OUT_DIR), current_lists_target("", 1));
}

TEST(AUsersListFolderIsInTheUsersSaveOfTheApps)
{
    char folder[USER_LISTS_DIR_BYTES];
    CHECK(user_lists_directory_of(1, folder) && std::string(folder) == kLists);
    CHECK(user_lists_directory_of(99999999, folder) &&
          std::string(folder) == "/dev_hdd0/home/99999999/savedata/" CSU_USER_SAVE_FOLDER "/");
    CHECK(!user_lists_directory_of(0, folder));
    CHECK(!user_lists_directory_of(-1, folder));
    CHECK(!user_lists_directory_of(100000000, folder));
    char path[USER_LISTS_DIR_BYTES + 16];
    fake_set_user(12);
    CHECK_EQUAL(12, user_lists_current_user());
    CHECK_EQUAL(std::string("/dev_hdd0/home/00000012/savedata/" CSU_USER_SAVE_FOLDER "/MENU.XML"),
                std::string(path, user_lists_path("MENU.XML", path, sizeof path)));
    CHECK_EQUAL(std::string("/dev_hdd0/home/00000003/savedata/" CSU_USER_SAVE_FOLDER "/MENU.XML"),
                std::string(path, user_lists_file_of(3, "MENU.XML", path, sizeof path)));
    CHECK_EQUAL(std::size_t(0), user_lists_file_of(0, "MENU.XML", path, sizeof path));
    CHECK_EQUAL(std::size_t(0), user_lists_path("MENU.XML", path, USER_LISTS_DIR_BYTES));
    fake_set_user(0);
    CHECK_EQUAL(std::size_t(0), user_lists_path("MENU.XML", path, sizeof path));
    fake_set_user(1);
}

TEST(AListsFolderAndItsFilesAreTheFolderItIsIn)
{
    const std::string url = std::string("xmb://localhost") + kLists + "SA_TA.XML#csu_saves_view";
    CHECK_EQUAL(std::string("xmb://localhost").size() + std::strlen(kLists),
                list_file_folder(url.c_str()));
    char path[USER_LISTS_DIR_BYTES + 16];
    CHECK_EQUAL(std::string(kLists) + "ROWS.TXT",
                std::string(path, list_file_path(url.c_str(), "ROWS.TXT", path, sizeof path)));
    CHECK_EQUAL(std::size_t(0), list_file_path(url.c_str(), "ROWS.TXT", path, 20));
    CHECK_EQUAL(std::size_t(0), list_file_folder("xmb://localhost/dev_hdd0/tmp/SA_TA.XML#v"));
    // The folder the folder row opens, which Cobra maps to the user's or the signed-out lists.
    const std::string mapped =
        std::string("xmb://localhost") + CSU_CURRENT_DIR + "MENU.XML#csu_menu_view";
    CHECK_EQUAL(std::string("xmb://localhost").size() + CSU_LIST_FOLDER_LENGTH,
                list_file_folder(mapped.c_str()));
    CHECK_EQUAL(std::string(CSU_CURRENT_DIR) + "ROWS.TXT",
                std::string(path, list_file_path(mapped.c_str(), "ROWS.TXT", path, sizeof path)));
    CHECK_EQUAL(std::size_t(0),
                list_file_path("xcb://localhost/query?x", "ROWS.TXT", path, sizeof path));
    // The row index of the folder, as the panel and the menu's target find a row in it.
    CHECK_EQUAL(std::string(CSU_CURRENT_DIR) + CSU_ROWS_FILE_NAME,
                std::string(path, list_file_rows_path(mapped.c_str(), path, sizeof path)));
    CHECK_EQUAL(std::size_t(0), list_file_rows_path("xcb://localhost/query?x", path, sizeof path));
}

TEST(TheMenuReadsTheListsOfTheFolderItsRowWasOn)
{
    const ConsoleFiles files;
    // The folder row's lists mapped to other lists than the logged-in user's, as on a firmware
    // whose logins the launcher does not follow.
    const std::string other = "/dev_hdd0/home/00000002/savedata/" CSU_USER_SAVE_FOLDER "/";
    std::filesystem::create_directories(files.root + other);
    files.Put(kRows, Record("S", "BLES00001-MINE", "BLES00001"));
    files.Put(other + CSU_ROWS_FILE_NAME, Record("S", "BLES00001-SHOWN", "BLES00001"));
    const std::string record = Record("S", "BLES00001-SHOWN", "BLES00001");
    CHECK(menu_target_write(MENU_PLACE_CLOUD, xmb_view{'d', 't'}, other.c_str(), record.c_str()));
    char folder[MENU_TARGET_FOLDER_BYTES];
    CHECK(menu_target_folder(folder) && other == folder);
    save_batch *game = save_batch_of_game("BLES00001");
    CHECK(game != nullptr && game->count == 1 &&
          std::strcmp(game->saves[0].name, "BLES00001-SHOWN") == 0);
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    char path[SAVE_BATCH_VIEW_FILE_BYTES];
    CHECK_EQUAL(other + "SELECT_D.XML",
                std::string(path, save_batch_view_file("csu_select_d", path, sizeof path)));
    // A folder of another length is no list folder: no target is written.
    CHECK(
        !menu_target_write(MENU_PLACE_CLOUD, xmb_view{'d', 't'}, "/dev_hdd0/tmp/", record.c_str()));
    // Without a target, the logged-in user's.
    std::remove((files.root + CSU_MENU_TARGET).c_str());
    CHECK(!menu_target_folder(folder));
    game = save_batch_of_game("BLES00001");
    CHECK(game != nullptr && game->count == 1 &&
          std::strcmp(game->saves[0].name, "BLES00001-MINE") == 0);
    if (game != nullptr)
    {
        save_batch_free(game);
    }
    CHECK(files.LeftNothing());
}

TEST(TheAppsOwnSaveIsNoneOfTheSavesToChooseFrom)
{
    const ConsoleFiles files;
    const std::string savedata = TEST_USER_SAVEDATA;
    PutSave(files, savedata, "BLES00001-OPEN", Sfo("Game One", 0), 1);
    PutSave(files, savedata, CSU_USER_SAVE_FOLDER, Sfo("Cloud Save Utility", 1), 1);
    save_batch *batch = local_saves_of(savedata.c_str());
    CHECK(batch != nullptr && batch->count == 1 &&
          std::string(batch->saves[0].name) == "BLES00001-OPEN");
    if (batch != nullptr)
    {
        save_batch_free(batch);
    }
    CHECK(local_saves_of_save(savedata.c_str(), CSU_USER_SAVE_FOLDER) == nullptr);
    CHECK(files.LeftNothing());
}
