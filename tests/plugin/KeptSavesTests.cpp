// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The saves in the cloud a delete leaves there, as the save menu tells them before it asks: which
 * saves the logged-in user has, that only those are cleared, the order their notices come in, what
 * follows the last, and the notice's text.
 */
#include "../Check.h"
#include "ConsoleFiles.h"
#include "TestBatch.h"

extern "C"
{
#include "destination.h"
#include "kept_saves.h"
#include "kept_saves_rule.h"
#include "save_batch.h"
}

#include <json-c/json.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace
{
/** The logged-in user of ConsoleFiles. */
const destination kUser{DESTINATION_USER, 1, nullptr};
/** The save menu's texts, as its RCO is built from them; the tests run in tests/. */
const char kMenuTexts[] = "../plugin/menu/csu_menu.json";

/** The user's save folder of a name on the PC. */
std::string UserSaveFolder(const ConsoleFiles &files, const char *name)
{
    return files.root + TEST_USER_SAVEDATA "/" + name;
}

/** Gives the user a save of each name: its folder with its PARAM.SFO. */
void PutUserSaves(const ConsoleFiles &files, const std::vector<const char *> &names)
{
    for (const char *name : names)
    {
        std::filesystem::create_directories(UserSaveFolder(files, name));
        std::ofstream(UserSaveFolder(files, name) + "/PARAM.SFO") << "sfo";
    }
}

/** A reader of the saves a user has: its context is the names, a std::vector<const char *>. */
int HasName(const char *name, const void *context)
{
    const auto &names = *static_cast<const std::vector<const char *> *>(context);
    return std::any_of(names.begin(), names.end(),
                       [name](const char *had) { return std::strcmp(had, name) == 0; });
}

/** The saves a user has, and how often each name was looked for. */
struct CountedReads
{
    std::vector<const char *> had;
    std::map<std::string, int> looked;
};

/** A reader that counts what it is asked: its context is a CountedReads. */
int CountLook(const char *name, const void *context)
{
    auto &reads = *const_cast<CountedReads *>(static_cast<const CountedReads *>(context));
    ++reads.looked[name];
    return HasName(name, &reads.had);
}

/** A text of the save menu's RCO by its label; empty when it has none. */
std::string MenuText(const char *label)
{
    json_object *root = json_object_from_file(kMenuTexts);
    json_object *texts = nullptr;
    json_object *text = nullptr;
    std::string found;
    if (root != nullptr && json_object_object_get_ex(root, "texts", &texts) &&
        json_object_object_get_ex(texts, label, &text))
    {
        found = json_object_get_string(text);
    }
    json_object_put(root);
    return found;
}
} // namespace

TEST(TheUserHasASaveOnlyWithItsParamSfo)
{
    const ConsoleFiles files;
    PutUserSaves(files, {"BLES00001-A"});
    // A folder without its PARAM.SFO is no save: the delete is for it.
    std::filesystem::create_directories(UserSaveFolder(files, "BLES00001-B"));
    std::ofstream(UserSaveFolder(files, "BLES00001-B") + "/ICON0.PNG") << "png";
    CHECK(kept_saves_user_has(&kUser, "BLES00001-A"));
    CHECK(!kept_saves_user_has(&kUser, "BLES00001-B"));
    CHECK(!kept_saves_user_has(&kUser, "BLES00001-C"));
    // Another user has none of them.
    const destination other{DESTINATION_USER, 2, nullptr};
    CHECK(!kept_saves_user_has(&other, "BLES00001-A"));
    CHECK(files.LeftNothing());
}

TEST(TheUsersSavesOnDiskAreLeftOutOfTheDelete)
{
    const ConsoleFiles files;
    PutUserSaves(files, {"BLES00001-A"});
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B"}, true));
    CHECK_EQUAL(1u, kept_saves_leave_out_user(&kUser, saves.batch()));
    CHECK(saves.batch()->saves[0].kept && !saves.batch()->saves[1].kept);
    CHECK(files.LeftNothing());
}

TEST(ADeleteKeepsTheTickedSavesTheUserHasAndClearsOnlyThose)
{
    const std::vector<const char *> had{"BLES00001-A", "BLES00001-C", "BLES00001-D"};
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C", "BLES00001-D"}, true));
    save_batch *batch = saves.batch();
    batch->saves[3].selected = 0;
    const std::vector<const char *> nothing;
    CHECK_EQUAL(0u, kept_saves_leave_out(batch, HasName, &nothing));
    // D is the user's, but not ticked: the delete is not for it, and it is not kept either. Only B
    // is left for the delete.
    CHECK_EQUAL(2u, kept_saves_leave_out(batch, HasName, &had));
    CHECK(!batch->saves[0].selected && batch->saves[1].selected && !batch->saves[2].selected &&
          !batch->saves[3].selected);
    CHECK(batch->saves[0].kept && !batch->saves[1].kept && batch->saves[2].kept &&
          !batch->saves[3].kept);
    uint32_t kilobytes = 0;
    CHECK_EQUAL(1u, save_batch_selected(batch, &kilobytes));
}

TEST(ASaveKeptBeforeIsLookedForAnew)
{
    const std::vector<const char *> had{"BLES00001-A", "BLES00001-C"};
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C"}, true));
    save_batch *batch = saves.batch();
    CHECK_EQUAL(2u, kept_saves_leave_out(batch, HasName, &had));
    // A is ticked again, C stays cleared: C is no longer kept, A is again.
    batch->saves[0].selected = 1;
    CHECK_EQUAL(1u, kept_saves_leave_out(batch, HasName, &had));
    CHECK(batch->saves[0].kept && !batch->saves[2].kept);
}

TEST(EachTickedSaveIsLookedForOnce)
{
    CountedReads reads{{"BLES00001-B"}, {}};
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C"}, true));
    saves.batch()->saves[2].selected = 0;
    kept_saves_leave_out(saves.batch(), CountLook, &reads);
    CHECK_EQUAL(1, reads.looked["BLES00001-A"]);
    CHECK_EQUAL(1, reads.looked["BLES00001-B"]);
    // A save not ticked is not looked for.
    CHECK(reads.looked.count("BLES00001-C") == 0);
}

TEST(TheNoticesFollowTheKeptSavesInTheBatchsOrder)
{
    const std::vector<const char *> had{"BLES00001-B", "BLES00001-D"};
    TestBatch saves(Saves({"BLES00001-A", "BLES00001-B", "BLES00001-C", "BLES00001-D"}, true));
    save_batch *batch = saves.batch();
    CHECK_EQUAL(2u, kept_saves_leave_out(batch, HasName, &had));
    CHECK_EQUAL(1u, kept_saves_next(batch, 0));
    CHECK_EQUAL(1u, kept_saves_next(batch, 1));
    CHECK_EQUAL(3u, kept_saves_next(batch, 2));
    // After the last, and from past the batch's end, none follows.
    CHECK_EQUAL(4u, kept_saves_next(batch, 4));
    CHECK_EQUAL(4u, kept_saves_next(batch, 9));
    TestBatch none(Saves({"BLES00001-A", "BLES00001-C"}, true));
    CHECK_EQUAL(0u, kept_saves_leave_out(none.batch(), HasName, &had));
    CHECK_EQUAL(2u, kept_saves_next(none.batch(), 0));
}

TEST(AfterTheLastNoticeTheRestIsAskedElseTheSelectionOrTheEndFollows)
{
    const std::vector<const char *> some{"BLES00001-A"};
    TestBatch rest(Saves({"BLES00001-A", "BLES00001-B"}, true));
    kept_saves_leave_out(rest.batch(), HasName, &some);
    CHECK_EQUAL(KEPT_SAVES_ASK, kept_saves_after(rest.batch(), 1));
    CHECK_EQUAL(KEPT_SAVES_ASK, kept_saves_after(rest.batch(), 0));
    const std::vector<const char *> all{"BLES00001-A", "BLES00001-B"};
    TestBatch kept(Saves({"BLES00001-A", "BLES00001-B"}, true));
    kept_saves_leave_out(kept.batch(), HasName, &all);
    CHECK_EQUAL(KEPT_SAVES_SELECTION, kept_saves_after(kept.batch(), 1));
    CHECK_EQUAL(KEPT_SAVES_END, kept_saves_after(kept.batch(), 0));
}

TEST(TheNoticeIsAWholeSentenceWithNoPlaceForASavesName)
{
    const std::string text = MenuText("msg_csu_kept_save");
    CHECK(!text.empty());
    CHECK(text.find('%') == std::string::npos);
}
