// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "SaveFiles.h"
#include "SyncFixtures.h"
#include "TestCloud.h"
#include "TestConsole.h"
#include "XmbFixtures.h"

#include "sync/CloudStorage.h"
#include "sync/ParamSfo.h"
#include "sync/SaveArchives.h"
#include "sync/SaveScanner.h"
#include "sync/SaveStore.h"
#include "sync/Sync.h"
#include "sync/SyncDisplay.h"
#include "sync/Tar.h"
#include "xmb/XmbLists.h"
#include "xmb/XmbWrite.h"
#include "csu_paths.h"

#include <mbedtls/md.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
/** Whether a bar said the text at some time. */
bool Shown(const std::vector<std::string> &texts, const std::string &text)
{
    return std::find(texts.begin(), texts.end(), text) != texts.end();
}
} // namespace

TEST(ArchiveKeepsTheBytesOfTheArchivesUploadedBefore)
{
    Setup setup;
    setup.console.Put(std::string(kSavedata) + "/BLES00009-GOLD/B.BIN", "bb", kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLES00009-GOLD/A.BIN", "a", kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLES00009-GOLD/PARAM.SFO", "sfo", kWritten);
    setup.Run();
    // An archive's bytes are fixed: the same save is the same archive, whichever app version made
    // it, so a save uploaded before is never taken for a changed one.
    const std::string archive = setup.cloud.Items().at(setup.ArchiveId("BLES00009-GOLD")).content;
    unsigned char digest[16];
    mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_MD5),
               reinterpret_cast<const unsigned char *>(archive.data()), archive.size(), digest);
    std::string md5;
    for (const unsigned char byte : digest)
    {
        char hex[3];
        std::snprintf(hex, sizeof hex, "%02x", byte);
        md5 += hex;
    }
    CHECK_EQUAL(std::string("2ff7db155557c8446ae4af2739360692"), md5);
}

TEST(LargeSaveIsUploadedAndDownloadedAPieceAtATime)
{
    Setup setup;
    PutSaves(setup.console);
    // Larger than the pieces a large file moves in, and not a whole number of them.
    std::string big(2 * 1024 * 1024 + 700, '\0');
    for (std::size_t i = 0; i < big.size(); ++i)
    {
        big[i] = static_cast<char>(i % 251);
    }
    setup.console.Put(std::string(kSave) + "/BIG.DAT", big, kWritten);
    setup.Run();
    // The archive is the one a save always gave, so its MD5 matches the archives uploaded before.
    std::string data;
    std::string sfo;
    setup.console.Read(std::string(kSave) + "/DATA.BIN", data);
    setup.console.Read(std::string(kSave) + "/PARAM.SFO", sfo);
    CHECK(setup.cloud.Items().at(setup.ArchiveId("BLES00001-SAVE")).content ==
          MakeTar({{"BIG.DAT", big}, {"DATA.BIN", data}, {"PARAM.SFO", sfo}}));
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    std::string downloaded;
    CHECK(other.Read(std::string(kSave) + "/BIG.DAT", downloaded));
    CHECK(downloaded == big);
}

TEST(FirstSyncUploadsOneArchivePerSaveOfTheUserAlone)
{
    Setup setup;
    PutSaves(setup.console);
    CHECK(setup.Run());
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
    const std::vector<TarFile> files = setup.Archive("BLES00001-SAVE");
    CHECK_EQUAL(std::size_t(2), files.size());
    CHECK_EQUAL(std::string("data-1"), files[0].content);
}

TEST(SyncShowsTheGameOfEachSaveItMoves)
{
    Setup setup;
    PutSaves(setup.console);
    CHECK(setup.Run(setup.console, kSavedata));
    // A save without its PARAM.SFO's title is named by its game's ID.
    CHECK(Shown(setup.display.currentTexts, "Uploading Game One"));
    CHECK(Shown(setup.display.currentTexts, "Uploading BLUS00002"));
    CHECK(Shown(setup.display.overallTexts, "Saves: 2 of 2"));
    TestConsole other;
    CHECK(setup.Run(other, kSavedata));
    CHECK(Shown(setup.display.currentTexts, "Downloading Game One"));
}

TEST(UnchangedRerunUploadsNothing)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const int creates = setup.cloud.Creates();
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(SyncWithNothingToMoveBringsNoBarUp)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    CHECK(setup.display.barChanges > 0);
    setup.display.barChanges = 0;
    setup.Run();
    CHECK_EQUAL(0, setup.display.barChanges);
}

TEST(ChangedSaveReplacesItsArchive)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const int creates = setup.cloud.Creates();
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "data-1 changed", kChanged);
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(1, setup.cloud.Updates());
    CHECK_EQUAL(std::string("data-1 changed"), setup.Archive("BLES00001-SAVE")[0].content);
}

TEST(UploadedSaveIsDatedByItsNewestFile)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kChanged);
    setup.Run();
    CHECK_EQUAL(CloudTime(kChanged), setup.cloud.Modified(setup.ArchiveId("BLES00001-SAVE")));
    // Now the file that sorts last is the newest.
    setup.console.Put(std::string(kSave) + "/PARAM.SFO", MakeSfo("Game One v2"), kChanged + 60);
    setup.Run();
    CHECK_EQUAL(CloudTime(kChanged + 60), setup.cloud.Modified(setup.ArchiveId("BLES00001-SAVE")));
}

TEST(TouchedButSameSaveUploadsNothing)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kChanged);
    setup.Run();
    setup.Run();
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(CreateWithLostAnswerIsTakenOverNextRun)
{
    Setup setup;
    PutSaves(setup.console);
    setup.cloud.LoseAnswerOfCreate(0);
    setup.Run();
    const int creates = setup.cloud.Creates();
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(0, setup.cloud.Updates());
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
}

TEST(NewConsoleGetsTheBackupUnderAnotherUserNumber)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    // The same person is user 2 there; the console made that user's savedata directory.
    for (const char *directory : {"/dev_hdd0", "/dev_hdd0/home", "/dev_hdd0/home/00000002",
                                  "/dev_hdd0/home/00000002/savedata"})
    {
        other.MakeDirectory(directory);
    }
    CHECK(setup.Run(other, "/dev_hdd0/home/00000002/savedata"));
    CHECK_EQUAL(std::string("data-1"),
                other.Content("/dev_hdd0/home/00000002/savedata/BLES00001-SAVE/DATA.BIN"));
    CHECK_EQUAL(std::string("data-2"),
                other.Content("/dev_hdd0/home/00000002/savedata/BLUS00002-AUTO/DATA.BIN"));
}

TEST(SaveChangedOnAnotherConsoleIsDownloaded)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/OLD.BIN", "old", kWritten);
    setup.Run();
    TestConsole other;
    other.MakeDirectories("/dev_hdd0/home/00000001/savedata");
    setup.Run(other, kSavedata);
    other.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    other.Remove(std::string(kSave) + "/OLD.BIN");
    setup.Run(other, kSavedata);
    setup.Run();
    CHECK_EQUAL(std::string("played on"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(!setup.console.Exists(std::string(kSave) + "/OLD.BIN"));
    // What was downloaded is the base now: the next run has nothing to do.
    const int updates = setup.cloud.Updates();
    setup.Run();
    CHECK_EQUAL(updates, setup.cloud.Updates());
}

TEST(SaveChangedOnBothSidesIsLeftAsItIsWithoutAnAnswer)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.ChangeOnBothSides();
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK_EQUAL(std::size_t(0), setup.display.Question(0).find("Game One (BLES00001):\n"));
    CHECK_EQUAL(std::string("played here"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK_EQUAL(std::string("played there"), setup.Archive("BLES00001-SAVE")[0].content);
}

TEST(SaveChangedOnBothSidesIsDownloadedOnYes)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.ChangeOnBothSides();
    setup.display.answers = {Answer::Yes};
    setup.Run();
    CHECK_EQUAL(std::string("played there"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
}

TEST(SaveChangedOnBothSidesIsLeftAsItIsWhenTheSecondQuestionGoesUnanswered)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.ChangeOnBothSides();
    // No to the first; the app closes before the second is answered.
    setup.display.answers = {Answer::No};
    setup.Run();
    CHECK_EQUAL(std::size_t(2), setup.display.questions.size());
    CHECK_EQUAL(std::string("played there"), setup.Archive("BLES00001-SAVE")[0].content);
    CHECK_EQUAL(std::string("played here"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
}

TEST(SaveChangedOnBothSidesIsUploadedOnlyWhenAskedToo)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.ChangeOnBothSides();
    // Neither way: both copies stay, and the next sync asks again.
    setup.display.answers = {Answer::No, Answer::No};
    setup.Run();
    CHECK_EQUAL(std::string("played there"), setup.Archive("BLES00001-SAVE")[0].content);
    CHECK_EQUAL(std::string("played here"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(setup.display.Question(1).find("Replace the cloud's copy with this PS3's?") !=
          std::string::npos);
    // Not the cloud's, but this PS3's: it is uploaded.
    setup.display.answers = {Answer::No, Answer::Yes};
    setup.Run();
    CHECK_EQUAL(std::string("played here"), setup.Archive("BLES00001-SAVE")[0].content);
    setup.Run();
    CHECK_EQUAL(std::size_t(4), setup.display.questions.size());
}

TEST(SaveDeletedOnTheConsoleIsNotDownloadedAgainWithoutAnAnswer)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK(!setup.console.Exists(kSave));
    CHECK_EQUAL(std::size_t(2), setup.Archive("BLES00001-SAVE").size());
}

TEST(SaveDeletedOnTheConsoleComesBackOnYes)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.display.answers = {Answer::Yes};
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
}

TEST(SaveDeletedOnTheConsoleStaysInTheCloudOnNoAndIsAskedAgain)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.display.answers = {Answer::No};
    setup.Run();
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
    CHECK(!setup.console.Exists(kSave));
    setup.Run();
    CHECK_EQUAL(std::size_t(2), setup.display.questions.size());
    CHECK(!setup.console.Exists(kSave));
}

TEST(AFolderWithoutItsParamSfoIsNoSaveAndIsNotUploaded)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.MakeDirectories(std::string(kSavedata) + "/BLES00003-EMPTY");
    setup.console.Put(std::string(kSavedata) + "/BLES00004-BROKEN/DATA.BIN", "half", kWritten);
    CHECK(setup.Run());
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
    CHECK(setup.display.questions.empty());
}

TEST(ASaveWhoseFolderIsLeftEmptyAsksAsADeletedOne)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const int updates = setup.cloud.Updates();
    // Its folder stays, empty, as when the files went but not the folder.
    setup.DeleteSave("BLES00001-SAVE");
    setup.console.MakeDirectories(kSave);
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK_EQUAL(updates, setup.cloud.Updates());
    CHECK_EQUAL(std::size_t(2), setup.Archive("BLES00001-SAVE").size());
}

TEST(ASaveDownloadedAgainReplacesItsFolderWithoutItsParamSfo)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.console.Put(std::string(kSave) + "/LEFT.BIN", "left over", kChanged);
    setup.display.answers = {Answer::Yes};
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(!setup.console.Exists(std::string(kSave) + "/LEFT.BIN"));
}

TEST(ACloudSaveIsDownloadedOverAFolderOfItsNameWithoutItsParamSfo)
{
    Setup setup;
    TestConsole other;
    other.MakeDirectories(kSavedata);
    PutSaves(other);
    setup.Run(other, kSavedata);
    // Never synced here: no base, and the folder is no save, so nothing of it is kept.
    setup.console.Put(std::string(kSave) + "/LEFT.BIN", "left over", kWritten);
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(!setup.console.Exists(std::string(kSave) + "/LEFT.BIN"));
    CHECK(setup.display.questions.empty());
}

TEST(SaveDeletedHereButPlayedOnElsewhereSaysSo)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    other.Put(std::string(kSave) + "/DATA.BIN", "played there", kChanged);
    setup.Run(other, kSavedata);
    setup.DeleteSave("BLES00001-SAVE");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK(setup.display.Question(0).find("another PS3 has uploaded a newer copy") !=
          std::string::npos);
}

TEST(LongTitleFromTheCloudIsCut)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::string id = setup.ArchiveId("BLES00001-SAVE");
    // A title of 129 bytes whose last character, two bytes long, would be cut in half.
    const std::string title = std::string(127, 'a') + "\xc3\xa9";
    setup.cloud.SetDescription(id, title);
    setup.DeleteSave("BLES00001-SAVE");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK_EQUAL(std::size_t(0),
                setup.display.Question(0).find(std::string(127, 'a') + " (BLES00001):\n"));
}

TEST(SavesOfOneGameAreAskedAboutOnce)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSavedata) + "/BLES00001-SAVE2/PARAM.SFO", MakeSfo("Game One"),
                      kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLES00001-SAVE2/DATA.BIN", "data-3", kWritten);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.DeleteSave("BLES00001-SAVE2");
    setup.display.answers = {Answer::Yes};
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK(setup.display.Question(0).find("2 saves were deleted") != std::string::npos);
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK_EQUAL(std::string("data-3"),
                setup.console.Content(std::string(kSavedata) + "/BLES00001-SAVE2/DATA.BIN"));
}

TEST(NoAnswerEndsTheQuestions)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.DeleteSave("BLUS00002-AUTO");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
}

TEST(GameWithoutATitleIsNamedByItsId)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLUS00002-AUTO");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK_EQUAL(std::size_t(0), setup.display.Question(0).find("BLUS00002:\n"));
}

TEST(ArchiveCarriesTheGameTitleForEveryConsole)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    CHECK_EQUAL(std::string("Game One\n\n"),
                setup.cloud.Description(setup.ArchiveId("BLES00001-SAVE")));
    // The title comes from the cloud once the console has no PARAM.SFO left to read.
    setup.DeleteSave("BLES00001-SAVE");
    setup.Run();
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
    CHECK_EQUAL(std::size_t(0), setup.display.Question(0).find("Game One (BLES00001):\n"));
}

TEST(ArchiveCarriesTheSaveTextsForEveryConsole)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/PARAM.SFO",
                      MakeSfo(SaveTexts{"Game One", "Chapter 3", "Level 12"},
                              TestOwner(1, 'a', "0123456789abcdef")),
                      kWritten);
    setup.Run();
    CHECK_EQUAL(std::string("Game One\nChapter 3\nLevel 12"),
                setup.cloud.Description(setup.ArchiveId("BLES00001-SAVE")));
}

TEST(FailedListingStopsTheSync)
{
    Setup setup;
    PutSaves(setup.console);
    setup.cloud.FailSearches(true);
    CHECK(!setup.Run());
    CHECK_EQUAL(1, setup.cloud.Creates());
}

TEST(SaveGoneFromTheCloudIsUploadedAgain)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    for (const auto &item : setup.cloud.Items())
    {
        if (item.second.title == "BLES00001-SAVE.tar")
        {
            setup.cloud.Delete(item.first);
            break;
        }
    }
    setup.Run();
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
}

TEST(SaveGoneOnBothSidesIsForgotten)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::vector<TarFile> files = setup.Archive("BLES00001-SAVE");
    for (const auto &item : setup.cloud.Items())
    {
        if (item.second.title == "BLES00001-SAVE.tar")
        {
            setup.cloud.Delete(item.first);
            break;
        }
    }
    setup.console.Remove(std::string(kSave) + "/DATA.BIN");
    setup.console.Remove(std::string(kSave) + "/PARAM.SFO");
    setup.console.RemoveDirectory(kSave);
    setup.Run();
    // Without a base, an archive that turns up again is new to this console and is downloaded.
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE.tar", setup.rootId, octetMime, MakeTar(files)});
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
}

TEST(OfTwoArchivesOfASaveTheBaseKeepsItsOwn)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    std::string firstId;
    for (const auto &item : setup.cloud.Items())
    {
        if (item.second.title == "BLES00001-SAVE.tar")
        {
            firstId = item.first;
        }
    }
    setup.cloud.Delete(firstId);
    setup.Run();
    // Another console made an archive of the save under a lower id than this console's.
    setup.cloud.Store(firstId, TestCloudItem{"BLES00001-SAVE.tar", setup.rootId, octetMime,
                                             MakeTar({{"DATA.BIN", "played there"}})});
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(DamagedArchiveLeavesTheSaveAlone)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    const std::string id =
        setup.cloud.Store(TestCloudItem{"BLES00003-NEW.tar", setup.rootId, octetMime, "not a tar"});
    setup.Run();
    CHECK(!setup.console.Exists(std::string(kSavedata) + "/BLES00003-NEW"));
    // Without a base the next run tries again.
    setup.cloud.Store(id, TestCloudItem{"BLES00003-NEW.tar", setup.rootId, octetMime,
                                        MakeTar({{"DATA.BIN", "new"}})});
    setup.Run();
    CHECK_EQUAL(std::string("new"),
                setup.console.Content(std::string(kSavedata) + "/BLES00003-NEW/DATA.BIN"));
}

TEST(ArchiveDamagedOnTheWayLeavesTheSaveAlone)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    // A sound archive with bytes after its end still unpacks; only its MD5 tells.
    setup.cloud.Store(TestCloudItem{"BLES00003-NEW.tar", setup.rootId, octetMime,
                                    MakeTar({{"DATA.BIN", "new"}})});
    setup.cloud.DamageDownloads(true);
    setup.Run();
    CHECK(!setup.console.Exists(std::string(kSavedata) + "/BLES00003-NEW"));
}

TEST(OnlySaveArchivesAreDownloadedAndOfTwoTheFirst)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE.tar", setup.rootId, octetMime,
                                    MakeTar({{"DATA.BIN", "a copy"}})});
    setup.cloud.Store(
        TestCloudItem{"...tar", setup.rootId, octetMime, MakeTar({{"DATA.BIN", "outside"}})});
    setup.cloud.Store(TestCloudItem{"notes.txt", setup.rootId, octetMime, "notes"});
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    CHECK_EQUAL(std::string("data-1"), other.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(!other.Exists("/dev_hdd0/home/00000001/DATA.BIN"));
    CHECK(!other.Exists(std::string(kSavedata) + "/notes"));
}

TEST(SyncKeepsItsStateOnlyOnceItEnds)
{
    Setup setup;
    PutSaves(setup.console);
    KeptState run(setup.console);
    CHECK(Sync(setup.cloud, run.state, setup.console, setup.registry, setup.display, setup.clock,
               setup.rootId, kSavedata, setup.console.Scratch(), nullptr)
              .Run());
    // Every save got its base, which nothing wrote yet.
    CHECK_EQUAL(std::size_t(2), run.state.Names().size());
    CHECK_EQUAL(0, run.store.stores);
    // Staged for the run's one commit, which takes the XMB's lists with it.
    run.state.Stage();
    CHECK_EQUAL(0, run.store.stores);
    WriteUserXmbLists(run.save, MakeXmbLists(kXmbPlace, true, true, "", {}, kNewestByTitle));
    CHECK(run.save.Commit());
    // In one write of the user's save, its file kept from all but the save API.
    CHECK_EQUAL(1, run.store.stores);
    CHECK(run.store.kinds[xmbMenuFile] == SaveFileKind::Plain);
    CHECK(run.store.kinds["STATE.DAT"] == SaveFileKind::Protected);
    KeptState kept(setup.console);
    CHECK(kept.state.Names() == run.state.Names());
}

TEST(DownloadReplacesTheSaveFolderWholeWithoutWritingInTheSavedata)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSave) + "/OLD.BIN", "old", kWritten);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    // The save loses a file and changes another on the first console.
    setup.console.Remove(std::string(kSave) + "/OLD.BIN");
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    setup.Run();
    // The save is written elsewhere, then moved in.
    other.FailWritesIn(kSavedata, 0);
    setup.Run(other, kSavedata);
    CHECK(other.List(kSave) == (std::vector<std::string>{"DATA.BIN", "PARAM.SFO"}));
    CHECK_EQUAL(std::string("played on"), other.Content(std::string(kSave) + "/DATA.BIN"));
    // Nothing of the download is left in the work directory but the user's save.
    CHECK(other.List(other.Scratch()) == std::vector<std::string>{"save"});
}

TEST(DownloadThatCannotPutTheSaveInPlaceLeavesItAsItWas)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    setup.Run();
    // The work directory's names of the save folder a download replaces (SaveArchives.cpp).
    other.FailRenamesTo(other.Scratch() + "/BLES00001-SAVE.old");
    setup.Run(other, kSavedata);
    CHECK_EQUAL(std::string("data-1"), other.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(other.Exists(std::string(kSave) + "/PARAM.SFO"));
    CHECK(!other.Exists(other.Scratch() + "/BLES00001-SAVE.new"));
    // Its base still says it is the earlier copy, so the next run downloads it.
    other.FailRenamesTo(std::string());
    setup.Run(other, kSavedata);
    CHECK_EQUAL(std::string("played on"), other.Content(std::string(kSave) + "/DATA.BIN"));
}

TEST(ASaveThatCannotBePutBackStopsTheRunAndComesBackAtTheNextStart)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    setup.console.Put(std::string(kSavedata) + "/BLUS00002-AUTO/DATA.BIN", "played too", kChanged);
    setup.Run();
    // Neither the new folder nor the one moved aside gets into the save's place.
    CHECK(!setup.lost);
    other.FailRenamesTo(kSave);
    setup.Run(other, kSavedata);
    // The run tells of it, so that the user starts the app again, which puts the save back.
    CHECK(setup.lost);
    CHECK(!other.Exists(kSave));
    CHECK_EQUAL(std::string("data-1"),
                other.Content(other.Scratch() + "/BLES00001-SAVE.old/DATA.BIN"));
    // The saves after it are left alone.
    CHECK_EQUAL(std::string("data-2"),
                other.Content(std::string(kSavedata) + "/BLUS00002-AUTO/DATA.BIN"));
    other.FailRenamesTo(std::string());
    CleanUpSaveWrites(other, kSavedata, other.Scratch());
    CHECK_EQUAL(std::string("data-1"), other.Content(std::string(kSave) + "/DATA.BIN"));
}

TEST(SyncRegistersTheFoldersItDownloaded)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    // An upload writes no folder on the console.
    CHECK(setup.registry.folders.empty());
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    CHECK(setup.registry.folders ==
          (std::vector<std::string>{kSave, std::string(kSavedata) + "/BLUS00002-AUTO"}));
}

TEST(SyncRegistersNoFolderOfAFailedDownload)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.cloud.DamageDownloads(true);
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    CHECK(setup.registry.folders.empty());
}

TEST(ArchiveMadeAnewIsNotTakenForAChangeOfTheSave)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    // Another account after a sign-out, or another console, has an archive of its own.
    setup.cloud.Delete(setup.ArchiveId("BLES00001-SAVE"));
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE.tar", setup.rootId, octetMime,
                                    MakeTar({{"DATA.BIN", "someone else's"}})});
    setup.Run();
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK_EQUAL(std::size_t(1), setup.display.questions.size());
}

TEST(SaveOfAnotherConsoleIsDownloadedAsThisUsersOwn)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    StoreForeignSave(setup, kSound);
    setup.target = &kHere;
    setup.Run();
    const std::string folder = std::string(kSavedata) + "/" + kForeignSave;
    SaveOwner owner;
    CHECK(ReadSfoOwner(setup.console.Content(folder + "/PARAM.SFO"), owner) &&
          owner == kHere.owner);
    CHECK_EQUAL(std::string("five"), setup.console.Content(folder + "/DATA.BIN"));
    // Made this user's as it was downloaded, the save is not taken for a change of the user's.
    const int creates = setup.cloud.Creates();
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(SaveThatCannotBeMadeThisUsersIsDownloadedAsItIsAndIsNamed)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    StoreForeignSave(setup, kDamaged);
    KeptState kept(setup.console);
    Sync sync(setup.cloud, kept.state, setup.console, setup.registry, setup.display, setup.clock,
              setup.rootId, kSavedata, setup.console.Scratch(), &kHere);
    CHECK(sync.Run());
    CHECK(sync.NotResigned() == std::vector<std::string>{kForeignSave});
    SaveOwner owner;
    CHECK(ReadSfoOwner(
              setup.console.Content(std::string(kSavedata) + "/" + kForeignSave + "/PARAM.SFO"),
              owner) &&
          owner.userId == 1);
}

TEST(SaveSyncedAsItWasIsRegisteredToo)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    StoreForeignSave(setup, kDamaged);
    setup.target = &kHere;
    setup.Run();
    CHECK(setup.registry.folders ==
          std::vector<std::string>{std::string(kSavedata) + "/" + kForeignSave});
}

TEST(SaveKeptInTheCloudOnlyIsDownloadedOnlyWhenPicked)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    PutUsbSave(setup.console, kUsbSaves, "NPEB00003-USB", "usb");
    UploadFromUsb(setup, setup.console, {"NPEB00003-USB"});
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    CHECK(!other.Exists(std::string(kSavedata) + "/NPEB00003-USB"));
    CHECK(setup.display.questions.empty());
    {
        setup.target = &kHere;
        Browsing browsing(setup, other);
        CHECK(browsing.browser.Copy("NPEB00003-USB",
                                    CopyPlace{kSavedata, nullptr, &setup.registry, false},
                                    ExistingSave::Keep) == Copied::Done);
    }
    CHECK_EQUAL(std::string("usb"),
                other.Content(std::string(kSavedata) + "/NPEB00003-USB/DATA.BIN"));
    // Played on and uploaded, it is an ordinary save again.
    other.Put(std::string(kSavedata) + "/NPEB00003-USB/DATA.BIN", "played on", kChanged);
    setup.Run(other, kSavedata);
    CHECK(!setup.cloud.CloudOnly(setup.ArchiveId("NPEB00003-USB")));
}

TEST(SaveKeptInTheCloudOnlyThatTheConsoleHasTooIsTakenAsTheSame)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    PutUsbSave(setup.console, kUsbSaves, "NPEB00003-USB", "usb");
    UploadFromUsb(setup, setup.console, {"NPEB00003-USB"});
    // The console has the same save, without a base: the archive tells they are one.
    PutUsbSave(setup.console, kSavedata, "NPEB00003-USB", "usb");
    setup.Run();
    CHECK(setup.display.questions.empty());
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(TheAppsOwnSaveIsNeverSyncedNorUploadedFromAUsbDevice)
{
    Setup setup;
    PutSaves(setup.console);
    const std::string own = std::string(kSavedata) + "/" CSU_USER_SAVE_FOLDER;
    setup.console.Put(own + "/PARAM.SFO", MakeSfo("Cloud Save Utility"), kWritten);
    setup.console.Put(own + "/CONFIG.DAT", "sign-in", kWritten);
    PutUsbSave(setup.console, kUsbSaves, CSU_USER_SAVE_FOLDER, "usb");
    CHECK(SaveScanner(setup.console, kSavedata).Names() ==
          (std::vector<std::string>{"BLES00001-SAVE", "BLUS00002-AUTO"}));
    CHECK(SaveScanner(setup.console, kUsbSaves).Names().empty());
    CHECK(setup.Run());
    CHECK(setup.ArchiveId(CSU_USER_SAVE_FOLDER).empty());
    CHECK(!setup.ArchiveId("BLES00001-SAVE").empty());
}

TEST(AnArchiveInTheCloudOfTheAppsOwnSavesNameIsNoSaveOfAnyList)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    // An archive of the app's own save's name, which no Cloud Save Utility uploads.
    TestCloudItem item = setup.cloud.Items().at(setup.ArchiveId("BLES00001-SAVE"));
    item.title = CSU_USER_SAVE_FOLDER ".tar";
    setup.cloud.Store(item);
    TestConsole other;
    const std::string own = std::string(kSavedata) + "/" CSU_USER_SAVE_FOLDER;
    other.Put(own + "/CONFIG.DAT", "sign-in", kWritten);
    CHECK(setup.Run(other, kSavedata));
    CHECK(other.List(own) == std::vector<std::string>{"CONFIG.DAT"});
    CHECK_EQUAL(std::string("sign-in"), other.Content(own + "/CONFIG.DAT"));
    CHECK(other.Exists(kSave));
    Browsing browsing(setup, other);
    CHECK(!browsing.browser.Has(CSU_USER_SAVE_FOLDER));
    CHECK(browsing.browser.Has("BLES00001-SAVE"));
}

TEST(SyncCountsTheSavesItMovedAndThoseThatFailed)
{
    Setup setup;
    PutSaves(setup.console);
    {
        KeptState kept(setup.console);
        Sync sync(setup.cloud, kept.state, setup.console, setup.registry, setup.display,
                  setup.clock, setup.rootId, kSavedata, setup.console.Scratch(), nullptr);
        CHECK(sync.Run());
        CHECK_EQUAL(std::size_t(2), sync.UploadCount());
        CHECK_EQUAL(std::size_t(0), sync.DownloadCount());
        CHECK_EQUAL(std::size_t(0), sync.FailedCount());
    }
    // A console without them downloads both; damaged, neither arrives, and both count as failed.
    for (const bool damaged : {true, false})
    {
        TestConsole other;
        other.MakeDirectories(kSavedata);
        setup.cloud.DamageDownloads(damaged);
        KeptState kept(other);
        Sync sync(setup.cloud, kept.state, other, setup.registry, setup.display, setup.clock,
                  setup.rootId, kSavedata, other.Scratch(), nullptr);
        CHECK(sync.Run());
        CHECK_EQUAL(std::size_t(0), sync.UploadCount());
        CHECK_EQUAL(std::size_t(damaged ? 0 : 2), sync.DownloadCount());
        CHECK_EQUAL(std::size_t(damaged ? 2 : 0), sync.FailedCount());
    }
}
