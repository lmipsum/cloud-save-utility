// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "FolderSaveStore.h"
#include "SaveFiles.h"
#include "TestCloud.h"
#include "TestConsole.h"

#include "app/CancelHintRequest.h"
#include "app/CategoryFileWriter.h"
#include "app/CloudSaveText.h"
#include "app/FileSafety.h"
#include "app/LauncherSetup.h"
#include "app/Notice.h"
#include "app/SaveRegisterRequest.h"
#include "app/Config.h"
#include "app/Uninstall.h"
#include "app/UserSave.h"
#include "app/XmbCategory.h"
#include "app/XmbLists.h"
#include "app/XmbPick.h"
#include "app/UserSignIn.h"
#include "app/XmbWrite.h"
#include "csu_paths.h"
#include "drive/TrashAnswer.h"
#include "net/HttpStatus.h"
#include "sync/Clock.h"
#include "sync/CloudSaves.h"
#include "sync/GameName.h"
#include "sync/ParamPfd.h"
#include "sync/ParamSfo.h"
#include "sync/SaveBrowser.h"
#include "sync/SaveProgress.h"
#include "sync/SaveRegistry.h"
#include "sync/SaveScanner.h"
#include "sync/Sync.h"
#include "sync/SyncDisplay.h"
#include "sync/SyncState.h"
#include "sync/Tar.h"

#include <mbedtls/md.h>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <ctime>
#include <sstream>
#include <string>
#include <vector>

namespace
{
/** A display that keeps what the bars said, never asks to stop and answers from a script. */
class ScriptedDisplay : public SyncDisplay
{
  public:
    void SetText(ProgressBar bar, const std::string &text) override
    {
        (bar == ProgressBar::Overall ? overallTexts : currentTexts).push_back(text);
    }
    void Reset(ProgressBar) override {}
    void Advance(ProgressBar, unsigned int) override {}
    bool Cancelled() const override
    {
        return false;
    }
    Answer Ask(const std::string &question) override
    {
        questions.push_back(question);
        if (answers.empty())
        {
            return Answer::None;
        }
        const Answer answer = answers.front();
        answers.erase(answers.begin());
        return answer;
    }

    /** Given in turn; once they run out no answer comes, as when the app closes. */
    std::vector<Answer> answers;
    /** A question asked; empty when there were fewer, so a check fails instead of crashing. */
    std::string Question(std::size_t index) const
    {
        return index < questions.size() ? questions[index] : std::string();
    }

    /** Every question asked. */
    std::vector<std::string> questions;
    /** Every text of each bar, in turn. */
    std::vector<std::string> overallTexts;
    std::vector<std::string> currentTexts;
};

/** A clock the test moves by hand. */
class HandClock : public Clock
{
  public:
    std::time_t Seconds() const override
    {
        return now;
    }

    std::time_t now = 0;
};

/** A registry that keeps the folders it was asked to register, in turn. */
class RecordingRegistry : public SaveRegistry
{
  public:
    void Register(const std::string &folder) override
    {
        folders.push_back(folder);
    }

    std::vector<std::string> folders;
};

/** Whether a bar said the text at some time. */
bool Shown(const std::vector<std::string> &texts, const std::string &text)
{
    return std::find(texts.begin(), texts.end(), text) != texts.end();
}

// Saves written before the first sync.
const std::time_t kWritten = std::time(nullptr) - 3600;
// A later change on the console.
const std::time_t kChanged = kWritten + 60;

const char kSavedata[] = "/dev_hdd0/home/00000001/savedata";
const char kSave[] = "/dev_hdd0/home/00000001/savedata/BLES00001-SAVE";
// An upload's notice: the system's "Copy completed.", then where the saves went.
const char kUploaded[] = "Copy completed.\nSave Destination: Cloud Storage";

/**
 * Fills a console with the logged-in user's saves, another user's save of the same name, and a
 * memory card.
 */
/** Where a console's user keeps the user's save in the tests. */
std::string SaveFolder(const TestConsole &on)
{
    return on.Scratch() + "/save";
}

/** The sync state a console's user keeps in the user's save, loaded. */
struct KeptState
{
    explicit KeptState(TestConsole &on) : store(on, SaveFolder(on)), save(store), state(save)
    {
        save.Load();
        state.Load();
    }
    KeptState(const KeptState &) = delete;
    KeptState &operator=(const KeptState &) = delete;

    FolderSaveStore store;
    UserSave save;
    SyncState state;
};

void PutSaves(TestConsole &console)
{
    console.Put(std::string(kSave) + "/PARAM.SFO", MakeSfo("Game One"), kWritten);
    console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kWritten);
    console.Put("/dev_hdd0/home/00000001/savedata/BLUS00002-AUTO/DATA.BIN", "data-2", kWritten);
    console.Put("/dev_hdd0/home/00000002/savedata/BLES00001-SAVE/DATA.BIN", "other user", kWritten);
    console.Put("/dev_hdd0/savedata/vmc/CARD1.VM2", "card", kWritten);
}

/** A user of a console whose ids could be read, whom saves are made to belong to. */
const SaveTarget kHere{TestOwner(2, 'b', ""), std::string(kIdpsSize, '\x22')};

/** What the first sync of PutSaves() leaves in the Cloud Save Utility folder. */
const char kFirstSyncTree[] = "BLES00001-SAVE.tar\n"
                              "BLUS00002-AUTO.tar\n";

/** A cloud and the logged-in user's console, as runs of the app see them. */
struct Setup
{
    TestConsole console;
    TestCloud cloud;
    RecordingRegistry registry;
    ScriptedDisplay display;
    HandClock clock;
    std::string rootId;
    /** Whom saves downloaded are made to belong to; null to leave them as they are. */
    const SaveTarget *target = nullptr;

    Setup()
    {
        rootId = cloud.CreateFolder(driveFolderName, "root")["id"].Str();
    }

    /** One run of the app on a console, with the state that console kept, which it keeps. */
    bool Run(TestConsole &on, const std::string &savedata)
    {
        KeptState kept(on);
        const bool ran = Sync(cloud, kept.state, on, registry, display, clock, rootId, savedata,
                              on.Scratch(), target)
                             .Run();
        kept.state.Save();
        return ran;
    }

    /** One run of the app on the logged-in user's console. */
    bool Run()
    {
        return Run(console, kSavedata);
    }

    /** The cloud id of a save's archive; empty when there is none. */
    std::string ArchiveId(const std::string &save) const
    {
        for (const auto &item : cloud.Items())
        {
            if (item.second.title == save + ".tar")
            {
                return item.first;
            }
        }
        return std::string();
    }

    /**
     * Plays the save on another console of the same user, then on this one, so that it changed
     * on both sides since its base.
     */
    void ChangeOnBothSides()
    {
        TestConsole other;
        other.MakeDirectories(kSavedata);
        Run(other, kSavedata);
        other.Put(std::string(kSave) + "/DATA.BIN", "played there", kChanged);
        Run(other, kSavedata);
        console.Put(std::string(kSave) + "/DATA.BIN", "played here", kChanged);
    }

    /** Deletes a save on this console. */
    void DeleteSave(const std::string &save)
    {
        const std::string folder = std::string(kSavedata) + "/" + save;
        for (const std::string &file : console.List(folder))
        {
            console.Remove(folder + "/" + file);
        }
        console.RemoveDirectory(folder);
    }

    /** The files in the cloud's archive of a save. */
    std::vector<TarFile> Archive(const std::string &save) const
    {
        std::vector<TarFile> files;
        for (const auto &item : cloud.Items())
        {
            if (item.second.title == save + ".tar")
            {
                ReadTar(item.second.content, files);
            }
        }
        return files;
    }
};
/**
 * The cloud's saves as one console of the user sees them, to download or delete one by one; the
 * state is kept once it ends, as the app keeps it once an action ends.
 */
struct Browsing
{
    Browsing(Setup &setup, TestConsole &on)
        : store(on, SaveFolder(on)), save(store), state(save),
          browser(setup.cloud, state, on, setup.registry, setup.rootId, kSavedata, on.Scratch(),
                  setup.target)
    {
        save.Load();
        state.Load();
        browser.Refresh();
    }
    ~Browsing()
    {
        state.Save();
    }
    Browsing(const Browsing &) = delete;
    Browsing &operator=(const Browsing &) = delete;

    FolderSaveStore store;
    UserSave save;
    SyncState state;
    SaveBrowser browser;
};
} // namespace

TEST(ArchiveKeepsTheBytesOfTheArchivesUploadedBefore)
{
    Setup setup;
    setup.console.Put(std::string(kSavedata) + "/BLES00009-GOLD/B.BIN", "bb", kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLES00009-GOLD/A.BIN", "a", kWritten);
    setup.Run();
    // The MD5 an archive of these files had before archives were written a file at a time.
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
    CHECK_EQUAL(std::string("7ac9469dbf90f4831dc4e29f4bb1cc57"), md5);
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

TEST(ArchiveIsTheSameWhateverTheOrderAndReadsBack)
{
    const std::vector<TarFile> files = {{"PARAM.SFO", "sfo"}, {"DATA.BIN", std::string(700, 'x')}};
    const std::string archive = MakeTar(files);
    CHECK_EQUAL(archive, MakeTar({files[1], files[0]}));
    std::vector<TarFile> read;
    CHECK(ReadTar(archive, read));
    CHECK_EQUAL(std::size_t(2), read.size());
    CHECK_EQUAL(std::string("DATA.BIN"), read[0].name);
    CHECK_EQUAL(std::string(700, 'x'), read[0].content);
    CHECK_EQUAL(std::string("sfo"), read[1].content);
}

TEST(ArchiveThatLeavesTheSaveOrIsCutShortIsRefused)
{
    std::vector<TarFile> read;
    CHECK(!ReadTar(MakeTar({{"..", "x"}}), read));
    CHECK(!ReadTar(MakeTar({{"DIR/FILE", "x"}}), read));
    const std::string archive = MakeTar({{"DATA.BIN", "data"}});
    CHECK(!ReadTar(archive.substr(0, archive.size() - 1024), read));
    std::string damaged = archive;
    damaged[0] = 'X';
    CHECK(!ReadTar(damaged, read));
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

TEST(TimeLeftIsToldBySizeOnceTheSavesDoneTellEnough)
{
    const unsigned long long megabyte = 1024 * 1024;
    ScriptedDisplay display;
    HandClock clock;
    // Each save weighs its size and a megabyte more: 4 saves of 11 MB weigh 15 MB together.
    SaveProgress progress(display, clock, 4, 11 * megabyte);
    clock.now = 5;
    progress.Advance(megabyte);
    CHECK_EQUAL(std::string("Saves: 1 of 4"), display.overallTexts.back());
    // 4 MB took 24 s, so the 11 MB left take 66 s.
    clock.now = 24;
    progress.Advance(megabyte);
    CHECK_EQUAL(std::string("Saves: 2 of 4, about 1 min left"), display.overallTexts.back());
    // 6 MB took 60 s, so the last save's 9 MB take 90 s; nothing is left after it.
    clock.now = 60;
    progress.Advance(megabyte);
    CHECK_EQUAL(std::string("Saves: 3 of 4, about 2 min left"), display.overallTexts.back());
    clock.now = 150;
    progress.Advance(8 * megabyte);
    CHECK_EQUAL(std::string("Saves: 4 of 4"), display.overallTexts.back());
    CHECK_EQUAL(std::string("less than a minute left"), SaveProgress::TimeLeft(59));
    CHECK_EQUAL(std::string("about 1 min left"), SaveProgress::TimeLeft(89));
    CHECK_EQUAL(std::string("about 2 min left"), SaveProgress::TimeLeft(90));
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
    setup.Run();
    TestConsole other;
    other.MakeDirectories("/dev_hdd0/home/00000001/savedata");
    setup.Run(other, kSavedata);
    other.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    other.Remove(std::string(kSave) + "/PARAM.SFO");
    setup.Run(other, kSavedata);
    setup.Run();
    CHECK_EQUAL(std::string("played on"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(!setup.console.Exists(std::string(kSave) + "/PARAM.SFO"));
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

TEST(SaveTextsAreReadFromParamSfo)
{
    const SaveTexts texts =
        ReadSfoTexts(MakeSfo(SaveTexts{"Game One", "Chapter 3", "Level 12\nPlayed: 10:00"},
                             TestOwner(1, 'a', "0123456789abcdef")));
    CHECK_EQUAL(std::string("Game One"), texts.title);
    CHECK_EQUAL(std::string("Chapter 3"), texts.subtitle);
    CHECK_EQUAL(std::string("Level 12\nPlayed: 10:00"), texts.detail);
    CHECK_EQUAL(std::string(), ReadSfoTexts(MakeSfo("Game One")).detail);
}

TEST(DescriptionKeepsTheTextsLineByLine)
{
    const SaveTexts texts{"Game\nOne", "Chapter\n3", "Level 12\nPlayed: 10:00"};
    const std::string description = DescribeSave(texts);
    CHECK_EQUAL(std::string("Game One\nChapter 3\nLevel 12\nPlayed: 10:00"), description);
    const SaveTexts read = ReadDescription(description);
    CHECK_EQUAL(std::string("Game One"), read.title);
    CHECK_EQUAL(std::string("Chapter 3"), read.subtitle);
    CHECK_EQUAL(texts.detail, read.detail);
    // Empty texts keep their lines, which tells the description from an older one.
    CHECK_EQUAL(std::string("Game One\n\n"), DescribeSave(SaveTexts{"Game One", "", ""}));
    CHECK_EQUAL(std::string("Sub"),
                ReadDescription(DescribeSave(SaveTexts{"", "Sub", ""})).subtitle);
    CHECK_EQUAL(std::string("Ends\n"),
                ReadDescription(DescribeSave(SaveTexts{"T", "", "Ends\n"})).detail);
    CHECK_EQUAL(std::string("Game One"),
                ReadDescription(DescribeSave(SaveTexts{"Game\rOne", "", ""})).title);
    // An older description is the title alone, which may run over two lines.
    CHECK_EQUAL(std::string("Game One"), ReadDescription("Game One").title);
    const SaveTexts older = ReadDescription("Game\nOne");
    CHECK_EQUAL(std::string("Game One"), older.title);
    CHECK_EQUAL(std::string(), older.subtitle);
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

TEST(TextIsCutWhereACharacterStarts)
{
    CHECK_EQUAL(std::string("abc"), CutText("abc", 5));
    // "é" is two bytes; a cut in its middle leaves it out whole.
    CHECK_EQUAL(std::string("a"), CutText("a\xc3\xa9", 2));
    CHECK_EQUAL(std::string("a\xc3\xa9"), CutText("a\xc3\xa9", 3));
}

TEST(GameTitleIsReadFromParamSfo)
{
    const std::string sfo = MakeSfo("Game One");
    CHECK_EQUAL(std::string("Game One"), ReadSfoTitle(sfo));
    CHECK_EQUAL(std::string(), ReadSfoTitle(sfo.substr(0, sfo.size() - 4)));
    CHECK_EQUAL(std::string(), ReadSfoTitle("sfo-1"));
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
    CHECK(run.state.Save());
    // In one write of the user's save, its file kept from all but the save API.
    CHECK_EQUAL(1, run.store.stores);
    CHECK(run.store.kinds["STATE.DAT"] == SaveFileKind::Protected);
    KeptState kept(setup.console);
    CHECK(kept.state.Names() == run.state.Names());
}

TEST(DownloadReplacesTheSaveFolderWholeWithoutWritingInTheSavedata)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.Run(other, kSavedata);
    // The save loses a file and changes another on the first console.
    setup.console.Remove(std::string(kSave) + "/PARAM.SFO");
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    setup.Run();
    // The save is written elsewhere, then moved in.
    other.FailWritesIn(kSavedata, 0);
    setup.Run(other, kSavedata);
    CHECK(other.List(kSave) == std::vector<std::string>{"DATA.BIN"});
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

TEST(SaveWritesARunLeftAreCleanedUpAtTheStart)
{
    TestConsole console;
    const std::string work = "/dev_hdd0/game/CSUT00001DATA/USRDIR/work/00000001";
    // The work directory's names of a download's new folder and of the save folder it replaces
    // (SaveArchives.cpp).
    console.Put(work + "/BLES00001-SAVE.new/DATA.BIN", "half", kWritten);
    console.Put(work + "/BLUS00002-AUTO.old/DATA.BIN", "kept", kWritten);
    console.Put(work + "/BLES00003-DONE.old/DATA.BIN", "replaced", kWritten);
    console.Put(std::string(kSavedata) + "/BLES00003-DONE/DATA.BIN", "new", kChanged);
    console.Put(work + "/BLES00004-MOVE.tar", "archive", kWritten);
    console.Put(work + "/bles00005-lower.old/DATA.BIN", "odd", kWritten);
    CleanUpSaveWrites(console, kSavedata, work);
    // A folder not yet in place goes; one moved aside goes back where its save is missing.
    CHECK_EQUAL(std::string("kept"),
                console.Content(std::string(kSavedata) + "/BLUS00002-AUTO/DATA.BIN"));
    // Beside a save folder in place, one aside goes, as does one of a name no save can have.
    CHECK_EQUAL(std::string("new"),
                console.Content(std::string(kSavedata) + "/BLES00003-DONE/DATA.BIN"));
    CHECK(console.List(work) == std::vector<std::string>{"BLES00004-MOVE.tar"});
    CHECK(console.List(kSavedata) ==
          (std::vector<std::string>{"BLES00003-DONE", "BLUS00002-AUTO"}));
}

TEST(ARunCutOffWithBothFoldersOfASaveInTheWorkDirectoryPutsTheOneAsideBack)
{
    TestConsole console;
    const std::string work = "/dev_hdd0/game/CSUT00001DATA/USRDIR/work/00000001";
    console.Put(work + "/BLES00001-SAVE.new/DATA.BIN", "half", kWritten);
    console.Put(work + "/BLES00001-SAVE.old/DATA.BIN", "data-1", kWritten);
    console.MakeDirectories(kSavedata);
    CleanUpSaveWrites(console, kSavedata, work);
    CHECK_EQUAL(std::string("data-1"), console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(console.List(work).empty());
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
    other.FailRenamesTo(kSave);
    setup.Run(other, kSavedata);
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

TEST(BrowserListsTheGamesWithTheirSaves)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSavedata) + "/BLES00001-SAVE2/DATA.BIN", "data-3", kWritten);
    setup.Run();
    Browsing browsing(setup, setup.console);
    const std::vector<CloudGame> games = browsing.browser.Games();
    CHECK_EQUAL(std::size_t(2), games.size());
    if (games.size() == 2)
    {
        // By name from A to Z: a game without a title goes by its ID.
        CHECK_EQUAL(std::string("BLUS00002"), games[0].label);
        CHECK_EQUAL(std::string("BLUS00002-AUTO"), games[0].saves.front());
        CHECK_EQUAL(std::string("Game One (BLES00001)"), games[1].label);
        CHECK_EQUAL(std::string("Game One"), games[1].name);
        CHECK_EQUAL(std::size_t(2), games[1].saves.size());
    }
    CHECK_EQUAL(setup.cloud.Items().at(setup.ArchiveId("BLES00001-SAVE")).content.size(),
                static_cast<std::size_t>(browsing.browser.Save("BLES00001-SAVE").size));
}

TEST(BrowserTellsHowEachSaveIsOnTheConsole)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    CHECK(Browsing(setup, other).browser.Status("BLES00001-SAVE") == SaveStatus::Missing);
    CHECK(Browsing(setup, setup.console).browser.Status("BLES00001-SAVE") == SaveStatus::Same);
    // Touched but the same content is still the cloud's copy.
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kChanged);
    CHECK(Browsing(setup, setup.console).browser.Status("BLES00001-SAVE") == SaveStatus::Same);
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    CHECK(Browsing(setup, setup.console).browser.Status("BLES00001-SAVE") == SaveStatus::Different);
}

TEST(BrowserCopiesAMissingSaveToTheUserWithoutAsking)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.target = &kHere;
    Browsing browsing(setup, other);
    const CopyPlace own{kSavedata, nullptr, &setup.registry, false};
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own) == Copied::Done);
    CHECK(setup.display.questions.empty());
    CHECK_EQUAL(std::string("data-1"), other.Content(std::string(kSave) + "/DATA.BIN"));
    // What was copied is the base, as after a sync.
    const SaveBase *base = browsing.state.Find("BLES00001-SAVE");
    CHECK(base != nullptr && base->fileId == setup.ArchiveId("BLES00001-SAVE"));
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own) == Copied::Exists);
}

TEST(BrowserNeverCopiesOverASaveOfTheSameName)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played here", kChanged);
    Browsing browsing(setup, setup.console);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", CopyPlace{kSavedata, nullptr, &setup.registry,
                                                            false}) == Copied::Exists);
    CHECK_EQUAL(std::string("played here"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(setup.display.questions.empty());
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

TEST(BrowserRegistersOnlyTheSaveItCopied)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.target = &kHere;
    Browsing browsing(setup, other);
    const CopyPlace own{kSavedata, nullptr, &setup.registry, false};
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own) == Copied::Done);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own) == Copied::Exists);
    CHECK(setup.registry.folders == std::vector<std::string>{kSave});

    TestConsole third;
    third.MakeDirectories(kSavedata);
    setup.cloud.DamageDownloads(true);
    CHECK(Browsing(setup, third).browser.Copy("BLES00001-SAVE", own) == Copied::Failed);
    CHECK(setup.registry.folders == std::vector<std::string>{kSave});
}

TEST(CancelHintIsAskedForWithAFileThatTheWithdrawTakesAway)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/tmp");
    const std::string requestFile = "/dev_hdd0/tmp/csu_cancel_hint";
    CancelHintRequest hint(console, requestFile);
    hint.Ask();
    CHECK(console.Exists(requestFile));
    // Asked again as the bar shows again, it stays one ask.
    hint.Ask();
    CHECK_EQUAL(std::string(), console.Content(requestFile));
    hint.Withdraw();
    CHECK(!console.Exists(requestFile));
    // Nothing to take back is no failure.
    hint.Withdraw();
    CHECK(!console.Exists(requestFile));
}

TEST(RegisterRequestAddsALinePerFolder)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/tmp");
    const std::string requestFile = "/dev_hdd0/tmp/csu_register";
    SaveRegisterRequest request(console, requestFile);
    request.Register(kSave);
    request.Register(std::string(kSavedata) + "/BLUS00002-AUTO");
    CHECK_EQUAL(std::string(kSave) + "\n" + kSavedata + "/BLUS00002-AUTO\n",
                console.Content(requestFile));
}

namespace
{
const XmbPlace kXmbPlace{"/dev_hdd0/home/00000001/savedata/CSUT00001-DATA/",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/lists/",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/scripts/",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/act.txt",
                         "/dev_hdd0/tmp/launch",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/cloud_folder.png",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/utility_folder.png",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/view.txt"};
// The lists a user signed out sees.
const XmbPlace kSignedOutPlace{"/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/signout/",
                               kXmbPlace.sharedDirectory,
                               kXmbPlace.scriptDirectory,
                               kXmbPlace.actionFile,
                               kXmbPlace.launchRequest,
                               kXmbPlace.cloudIcon,
                               kXmbPlace.folderIcon,
                               kXmbPlace.viewFile};
const DateStyle kXmbDates{DateOrder::DayMonthYear, false, 0};

const XmbView kNewestByTitle{XmbSort::DateNewest, XmbGroup::ByTitle};

/** Whether a list's table of the key shows the icon. */
bool TableHasIcon(const std::string &list, const std::string &key, const std::string &icon)
{
    const std::size_t table = list.find("<Table key=\"" + key + "\">");
    const std::size_t pair = list.find("<Pair key=\"icon\"><String>" + icon + "</String>", table);
    return table != std::string::npos && pair < list.find("</Table>", table);
}

/** A save as XmbGames() lists it, with what a test looks at; its description is its subtitle. */
XmbSave ListedSave(const std::string &name, const std::string &title, const std::string &subtitle,
                   bool downloaded, const std::string &modified = "2026-01-01T10:00:00.000Z")
{
    XmbSave save;
    save.name = name;
    save.title = title;
    save.subtitle = subtitle;
    save.info = subtitle;
    save.modified = modified;
    save.titleId = TitleId(name);
    save.downloaded = downloaded;
    return save;
}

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
        CHECK_EQUAL(std::size_t(128), games[0].saves[0].subtitle.size());
        CHECK_EQUAL(std::size_t(1024), games[0].saves[0].detail.size());
    }
    // So every line of the rows' index fits the launcher plugin's line (plugin file_lines.h).
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", games, kNewestByTitle);
    std::istringstream index(ListFile(lists, xmbRowsFile));
    std::size_t longest = 0;
    for (std::string line; std::getline(index, line);)
    {
        longest = std::max(longest, line.size());
    }
    CHECK(longest > 2 * 1024 && longest < 4095);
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
    // The game's title: 128 backslashes on the XMB, escaped to 256 in the index.
    CHECK(saves.find("<String>" + std::string(128, backslash) + "</String>") != std::string::npos);
    const std::string tab(1, '\t');
    CHECK(index.find(tab + std::string(256, backslash) + tab) != std::string::npos);
    // The longest field, the detail, keeps 1024 bytes, escaped to 2048.
    CHECK(index.find(std::string(2048, backslash)) != std::string::npos);
    CHECK(index.find(std::string(2049, backslash)) == std::string::npos);
}

TEST(CopyProtectionIsReadFromTheSaveAttributes)
{
    const SaveOwner owner = TestOwner(1, 'a', "0123456789abcdef");
    CHECK(ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner, 1)));
    CHECK(ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner, 0x21)));
    CHECK(!ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner, 0x20)));
    // No attributes, or no PARAM.SFO at all.
    CHECK(!ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner)));
    CHECK(!ReadSfoCopyProtected(std::string()));
    CHECK(!ReadSfoCopyProtected(std::string("not a PARAM.SFO at all, just some text")));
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
                            "log sync\ndel /dev_hdd0/tmp/launch\n"
                            "logfile /dev_hdd0/tmp/launch\nlog launch\n"),
                XmbScriptText(kXmbPlace, XmbScript{"csu_sync", xmbSync}));
}

namespace
{
// The app's game data, which the app makes as it starts, its backups' folder in it.
const char kLauncherData[] = "/dev_hdd0/game/CSUT00001DATA/USRDIR";
const LauncherPlace kLauncherPlace{"/dev_hdd0/game/CSUT00001/USRDIR/plugins/launcher.sprx",
                                   "/dev_hdd0/boot_plugins.txt", CSU_BACKUP_DIR,
                                   "/dev_hdd0/tmp/csu_launcher_loaded"};
// When the tests set the launcher up: 2026-11-29 12:00:00 UTC, which names the boot list's copy.
const std::time_t kSetUp = 1795953600;
const std::string kBootListCopy = CSU_BACKUP_DIR "boot_plugins.txt.20261129-120000";
// The boot list's line of the plugin, where the app brings it.
const std::string kLauncherLine = "/dev_hdd0/game/CSUT00001/USRDIR/plugins/launcher.sprx\r\n";

/** Notes the plugin file as the launcher does once the console started with it. */
void LauncherStarts(TestConsole &console)
{
    FileStatus status = {0, 0};
    console.Status(kLauncherPlace.bundled, status);
    console.Put(kLauncherPlace.loadedFile, LauncherStamp(status), kWritten);
}
} // namespace

TEST(BootListGetsThePluginLineOnceAndKeepsTheOthers)
{
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx";
    CHECK_EQUAL(std::string("/p.sprx\r\n"), WithBootLine("", "/p.sprx"));
    // A last line without its end is ended before the plugin's goes after it.
    CHECK_EQUAL(webman + "\r\n/p.sprx\r\n", WithBootLine(webman, "/p.sprx"));
    CHECK_EQUAL(webman + "\n/p.sprx\r\n", WithBootLine(webman + "\n", "/p.sprx"));
    // A list that names the plugin already, whatever its line end, stays as it is.
    const std::string listed = "/p.sprx \r\n" + webman;
    CHECK_EQUAL(listed, WithBootLine(listed, "/p.sprx"));
    CHECK_EQUAL(webman + "\r\n/p.sprx.old\r\n/p.sprx\r\n",
                WithBootLine(webman + "\r\n/p.sprx.old\r\n", "/p.sprx"));
}

TEST(LauncherIsSetUpOnceAndAgainWhenTheAppBringsAnother)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin 1", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    std::string content;
    CHECK(console.Read(kLauncherPlace.bootList, content) && content == webman + kLauncherLine);
    // The list as it was is kept before the plugin's line is added.
    CHECK_EQUAL(webman, console.Content(kBootListCopy));
    // Until the console started with it, the plugin does not run.
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    LauncherStarts(console);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Unchanged);
    // An update brings another plugin, which runs from the next start; the boot list stays.
    // A size of its own, as the test's files all share one change time.
    console.Put(kLauncherPlace.bundled, "plugin 22", kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    CHECK_EQUAL(webman + kLauncherLine, console.Content(kLauncherPlace.bootList));
    LauncherStarts(console);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Unchanged);
}

TEST(EachBootListTheLineIsAddedToIsKeptAsACopyOfItsOwn)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    const std::string other = "/dev_hdd0/plugins/other.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    // The user's own list without the line: it is added again, and this list is kept too.
    console.Put(kLauncherPlace.bootList, other, kWritten);

    const LauncherSetup setup = SetUpLauncher(console, kLauncherPlace, kSetUp);

    CHECK(setup == LauncherSetup::Changed);
    CHECK_EQUAL(other + kLauncherLine, console.Content(kLauncherPlace.bootList));
    CHECK_EQUAL(webman, console.Content(kBootListCopy));
    CHECK_EQUAL(other, console.Content(kBootListCopy + "-2"));
}

TEST(ALauncherNotedFromAnotherFileNeedsARestart)
{
    TestConsole console;
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, kLauncherLine, kWritten);
    const FileStatus older = {std::string("plugin").size(), kWritten - 60};
    console.Put(kLauncherPlace.loadedFile, LauncherStamp(older), kWritten);

    const LauncherSetup setup = SetUpLauncher(console, kLauncherPlace, kSetUp);

    CHECK(setup == LauncherSetup::Changed);
    CHECK_EQUAL(kLauncherLine, console.Content(kLauncherPlace.bootList));
}

TEST(ALaunchersStampIsItsSizeAndChangeTimeInHex)
{
    const std::string stamp = LauncherStamp({0x1234, static_cast<std::time_t>(0x6a0b1c2d)});

    CHECK_EQUAL(std::string("00001234 6a0b1c2d"), stamp);
}

TEST(LauncherOnAConsoleWithoutABootListStartsOne)
{
    TestConsole console;
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    std::string content;
    CHECK(console.Read(kLauncherPlace.bootList, content) && content == kLauncherLine);
    CHECK(!console.Exists(CSU_BACKUP_DIR));
    // An app built without the plugin leaves everything as it is.
    TestConsole without;
    CHECK(SetUpLauncher(without, kLauncherPlace, kSetUp) == LauncherSetup::Failed);
    CHECK(!without.Exists(kLauncherPlace.bootList));
}

TEST(ABootListLeftOnlyUnderTheAppsNameGetsNoNewList)
{
    TestConsole console;
    const std::string kept = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList + ".csu.bak", kept, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Failed);
    CHECK(!console.Exists(kLauncherPlace.bootList));
    CHECK_EQUAL(kept, console.Content(kLauncherPlace.bootList + ".csu.bak"));
}

TEST(TheBootListIsReplacedWholeOrNotAtAll)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    // The new list cannot take the old one's place: the old one stays as it was.
    console.FailRenamesTo(kLauncherPlace.bootList);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Failed);
    console.FailRenamesTo(std::string());
    CHECK_EQUAL(webman, console.Content(kLauncherPlace.bootList));
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    CHECK_EQUAL(webman + kLauncherLine, console.Content(kLauncherPlace.bootList));
    CHECK(!console.Exists(kLauncherPlace.bootList + ".csu.bak"));
    CHECK(!console.Exists(kLauncherPlace.bootList + ".csu.new"));
}

TEST(NoticesTellResultsAndProblemsApart)
{
    // A result without the system's words is shown in the app's own, on one line.
    CHECK_EQUAL(std::string("The sync was stopped. Try again."),
                NotificationLine(Result("The sync was stopped.\nTry again.")));
    CHECK(!Result("Signed in.").problem);
    CHECK(Problem("Cannot reach Google.").problem);
    CHECK(ShownResult("BLES00001-SAVE", RemoveResult::Failed).problem);
    CHECK_EQUAL(std::string("{explore_plugin:msg_deleted}"),
                NotificationLine(ShownResult("BLES00001-SAVE", RemoveResult::Removed)));
}

TEST(FreeSpaceReadsInNumbersAloneAsTheSystemsOnlineStorage)
{
    const unsigned long long gigabyte = 1024ULL * 1024 * 1024;
    CHECK_EQUAL(std::string("11.8 GB / 15 GB"), ShownFreeSpace(gigabyte * 32 / 10, 15 * gigabyte));
    CHECK_EQUAL(std::string("850 MB / 1 GB"),
                ShownFreeSpace(gigabyte - 850ULL * 1024 * 1024, gigabyte));
    CHECK_EQUAL(std::string("2047 GB / 2048 GB"), ShownFreeSpace(gigabyte, 2048 * gigabyte));
    // Over its limit: nothing free.
    CHECK_EQUAL(std::string("0 MB / 15 GB"), ShownFreeSpace(16 * gigabyte, 15 * gigabyte));
    // A storage without a limit has no free space to tell.
    CHECK(ShownFreeSpace(gigabyte * 75 / 10, 0).empty());
}

TEST(AccountShowsItsNameAndItsAddressWithTheLocalPartHidden)
{
    const std::string dots = "•••";
    CHECK_EQUAL("j" + dots + "e@example.com", MaskedEmail("jane.doe@example.com"));
    CHECK_EQUAL("a" + dots + "c@x.hu", MaskedEmail("abc@x.hu"));
    // One or two letters keep their first alone, so that none is left whole.
    CHECK_EQUAL("a" + dots + "@x.hu", MaskedEmail("ab@x.hu"));
    CHECK_EQUAL("a" + dots + "@x.hu", MaskedEmail("a@x.hu"));
    // A letter of more than one byte is kept whole; the domain is never hidden.
    CHECK_EQUAL("é" + dots + "ü@sub.example.com", MaskedEmail("éva.mü@sub.example.com"));
    CHECK(MaskedEmail("").empty());
    CHECK_EQUAL("Name Surname (j" + dots + "e@example.com)",
                ShownAccount("Name Surname", "j.doe@example.com"));
    // Without a name, the masked address alone; without an address, the name alone.
    CHECK_EQUAL("j" + dots + "e@example.com", ShownAccount("", "j.doe@example.com"));
    CHECK_EQUAL(std::string("Name"), ShownAccount("Name", ""));
    CHECK(ShownAccount("", "").empty());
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
/**
 * A Game column's file like the system's: the utility in two views, as multi-line elements, with
 * the file's own line ends; without the utility when asked, so the folder goes first in the root.
 */
std::string GameColumn(const std::string &end, bool utility = true)
{
    const std::string query = utility ? "\t\t\t<Query" + end +
                                            "\t\t\t\tclass=\"type:x-xmb/folder-pixmap\"" + end +
                                            "\t\t\t\tkey=\"seg_sdps3\"" + end +
                                            "\t\t\t\tsrc=\"#seg_sdps3\"" + end + "\t\t\t\t/>" + end
                                      : std::string();
    const std::string view = "\t\t<Items>" + end + "\t\t\t<Query" + end +
                             "\t\t\t\tkey=\"seg_gamedata\"" + end + "\t\t\t\t/>" + end + query +
                             "\t\t\t<Query key=\"seg_welcome\" attr=\"seg_welcome\"/>" + end +
                             "\t\t</Items>" + end + "\t</View>" + end;
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>" + end + end + "<XMBML version=\"1.0\">" +
           end + "\t<View id=\"root\">" + end + view + "\t<View id=\"root_for_BDU\">" + end + view +
           "\t<View id=\"seg_sdps3\">" + end + "\t\t<Items>" + end + "\t\t</Items>" + end +
           "\t</View>" + end + "</XMBML>" + end;
}

/** The folder's element as an older version wrote it, its list at another address. */
const char kOlderElement[] = "<Query class=\"type:x-xmb/folder-pixmap\" key=\"csu_root\" "
                             "src=\"xmb://localhost/dev_hdd0/xmlhost/game_plugin/"
                             "csu_menu.xml#csu_menu_view\"/>";

/** A text with another put in after the first place of a third. */
std::string WithAfter(const std::string &text, const std::string &after, const std::string &added)
{
    std::string with = text;
    const std::size_t at = with.find(after);
    if (at != std::string::npos)
    {
        with.insert(at + after.size(), added);
    }
    return with;
}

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

namespace
{
/** A writable flash in a test console: a root it gives, and how often it was opened and closed. */
class TestFlash : public WritableFlash
{
  public:
    explicit TestFlash(const std::string &root) : m_root(root) {}

    std::string Open() override
    {
        ++opened;
        return m_root;
    }

    void Close() override
    {
        ++closed;
    }

    int opened = 0;
    int closed = 0;

  private:
    std::string m_root;
};

const char kSystemCategory[] = "/dev_flash/vsh/resource/explore/xmb/category_game.xml";
const char kWritableCategory[] = "/dev_blind/vsh/resource/explore/xmb/category_game.xml";
const char kCategoryCopies[] = CSU_BACKUP_DIR;

/**
 * A console with the app installed whose flash shows the Game column's file to the system and
 * under a writable root.
 */
void PutCategory(TestConsole &console, const std::string &content)
{
    console.Put(kSystemCategory, content, kWritten);
    console.Put(kWritableCategory, content, kWritten);
    console.Put("/dev_hdd0/tmp/marker", "", kWritten);
    console.MakeDirectories(CSU_DATA_DIR);
    console.SetFreeBytes(1024 * 1024);
}

/** The edit that puts the app's folder in. */
CategoryEdit InsertFolder(const std::string &category)
{
    return InsertXmbCategoryEntry(category, XmbCategoryEntry(kXmbPlace));
}

/**
 * Checks that an edit of the game column's file, refused once the flash was opened for it, leaves
 * the file and the flash as they were and keeps no copy.
 * @param failure makes the console fail one of the checks done with the flash open
 */
void CheckRefusedWithTheFlashOpen(const std::function<void(TestConsole &)> &failure)
{
    TestConsole console;
    PutCategory(console, GameColumn("\r\n"));
    failure(console);
    const std::string writable = console.Content(kWritableCategory);
    TestFlash flash("/dev_blind");

    const bool edited = EditCategoryFile(console, flash, InsertFolder, 0);

    CHECK(!edited);
    CHECK_EQUAL(1, flash.opened);
    CHECK_EQUAL(1, flash.closed);
    CHECK(!console.Exists(kCategoryCopies));
    CHECK_EQUAL(writable, console.Content(kWritableCategory));
    CHECK(console.List("/dev_blind/vsh/resource/explore/xmb") ==
          std::vector<std::string>{"category_game.xml"});
}
} // namespace

TEST(TheGameColumnsFileIsWrittenOnlyAfterEveryCheckAndACopy)
{
    const std::string original = GameColumn("\r\n");
    TestConsole console;
    PutCategory(console, original);
    TestFlash flash("/dev_blind");
    CHECK(EditCategoryFile(console, flash, InsertFolder, 1795953600));
    const std::string installed = console.Content(kWritableCategory);
    CHECK(RemoveXmbCategoryEntries(installed).content == original);
    CHECK_EQUAL(1, flash.opened);
    CHECK_EQUAL(1, flash.closed);
    // The file as it was is kept on the hard disk; nothing of the app's is left on the flash.
    CHECK(console.List(kCategoryCopies) ==
          std::vector<std::string>{"category_game.xml.20261129-120000"});
    CHECK_EQUAL(original, console.Content(std::string(kCategoryCopies) +
                                          "/category_game.xml.20261129-120000"));
    CHECK(console.List("/dev_blind/vsh/resource/explore/xmb") ==
          std::vector<std::string>{"category_game.xml"});
    // As the system shows it then, taking the folder out gives the file back byte for byte.
    console.Put(kSystemCategory, installed, kWritten);
    CHECK(EditCategoryFile(console, flash, RemoveXmbCategoryEntries, 1795953601));
    CHECK_EQUAL(original, console.Content(kWritableCategory));
    CHECK(console.List(kCategoryCopies).size() == 2);
}

TEST(TheGameColumnsFileWithNothingToChangeIsNotEvenOpened)
{
    TestConsole console;
    PutCategory(console, GameColumn("\r\n"));
    TestFlash flash("/dev_blind");

    const bool edited = EditCategoryFile(console, flash, RemoveXmbCategoryEntries, 0);

    CHECK(edited);
    CHECK_EQUAL(0, flash.opened);
    CHECK(!console.Exists(kCategoryCopies));
}

TEST(AGameColumnsFileTheAppDoesNotKnowIsRefusedWithTheFlashNotOpened)
{
    TestConsole console;
    PutCategory(console,
                WithAfter(GameColumn("\r\n"), "<XMBML version=\"1.0\">", "<!-- csu_root -->"));
    TestFlash flash("/dev_blind");

    const bool edited = EditCategoryFile(console, flash, InsertFolder, 0);

    CHECK(!edited);
    CHECK_EQUAL(0, flash.opened);
    CHECK(!console.Exists(kCategoryCopies));
}

TEST(TheGameColumnsFileIsLeftAloneWhenTheFlashCannotBeWritten)
{
    TestConsole console;
    PutCategory(console, GameColumn("\r\n"));
    TestFlash flash("");

    const bool edited = EditCategoryFile(console, flash, InsertFolder, 0);

    CHECK(!edited);
    CHECK(!console.Exists(kCategoryCopies));
}

TEST(TheGameColumnsFileIsLeftAloneWhenTheWritableRootShowsAnotherFile)
{
    CheckRefusedWithTheFlashOpen(
        [](TestConsole &console)
        { console.Put(kWritableCategory, GameColumn("\r\n") + " ", kWritten); });
}

TEST(TheGameColumnsFileIsLeftAloneWhenTheFlashHasTooLittleRoom)
{
    CheckRefusedWithTheFlashOpen([](TestConsole &console) { console.SetFreeBytes(64 * 1024); });
}

TEST(TheGameColumnsFileIsLeftAloneWhenTheFlashCannotTellItsRoom)
{
    CheckRefusedWithTheFlashOpen([](TestConsole &console) { console.ForgetFreeBytes(); });
}

TEST(TheGameColumnsFileIsLeftAloneWhenNoCopyOfItCanBeKept)
{
    const std::string original = GameColumn("\r\n");
    TestConsole console;
    PutCategory(console, original);
    console.FailWritesIn(kCategoryCopies, 0);
    TestFlash flash("/dev_blind");

    const bool edited = EditCategoryFile(console, flash, InsertFolder, 0);

    CHECK(!edited);
    CHECK_EQUAL(original, console.Content(kWritableCategory));
    CHECK(flash.closed == 1);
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

TEST(ABootListLeftOnlyUnderTheAppsNameIsLeftAlone)
{
    TestConsole console;
    const std::string kept = "/dev_hdd0/plugins/webftp_server.sprx\r\n" + kLauncherLine;
    console.Put(kLauncherPlace.bootList + ".csu.bak", kept, kWritten);
    CHECK(!RemoveLauncher(console, kLauncherPlace));
    CHECK(!console.Exists(kLauncherPlace.bootList));
    CHECK_EQUAL(kept, console.Content(kLauncherPlace.bootList + ".csu.bak"));
}

TEST(AFileIsReplacedSafelyAndOnlyTheAppsLeftoversGo)
{
    TestConsole console;
    const std::string path = "/dev_flash/vsh/category_game.xml";
    console.Put(path, "old", kWritten);
    console.Put(path + ".bak", "another tool's", kWritten);
    CHECK(ReplaceSafely(console, path, "new"));
    CHECK_EQUAL(std::string("new"), console.Content(path));
    CHECK_EQUAL(std::string("old"), console.Content(path + ".csu.bak"));
    RemoveReplaceLeftovers(console, path);
    CHECK(!console.Exists(path + ".csu.bak"));
    CHECK(!console.Exists(path + ".csu.new"));
    CHECK_EQUAL(std::string("another tool's"), console.Content(path + ".bak"));
    // The new file cannot take the old one's place: the old one is put back.
    console.FailRenamesTo(path + ".csu.bak");
    CHECK(!ReplaceSafely(console, path, "newer"));
    CHECK_EQUAL(std::string("new"), console.Content(path));
    CHECK(!console.Exists(path + ".csu.new"));
    // Neither the new file nor the old one can take the name: the old one is written back.
    console.FailRenamesTo(path);
    CHECK(!ReplaceSafely(console, path, "newer"));
    console.FailRenamesTo(std::string());
    CHECK_EQUAL(std::string("new"), console.Content(path));
    // The new file cannot be written: the old one is not touched.
    console.FailWritesIn("/dev_flash", 0);
    CHECK(!ReplaceSafely(console, path, "newest"));
    CHECK(!console.Exists(path + ".csu.new"));
}

TEST(ACopyOfAFileIsKeptAndNeverOverwritten)
{
    TestConsole console;
    console.MakeDirectories(CSU_DATA_DIR);
    const std::string directory = CSU_BACKUP_DIR;
    // 2026-11-29 12:00:00 UTC.
    const std::time_t when = 1795953600;
    const std::string first = KeepCopy(console, directory, "category_game.xml", "one", when);
    CHECK_EQUAL(directory + "category_game.xml.20261129-120000", first);
    const std::string second = KeepCopy(console, directory, "category_game.xml", "two", when);
    CHECK_EQUAL(first + "-2", second);
    CHECK_EQUAL(std::string("one"), console.Content(first));
    CHECK_EQUAL(std::string("two"), console.Content(second));
    console.FailWritesIn(directory, 0);
    CHECK(KeepCopy(console, directory, "category_game.xml", "three", when).empty());
    CHECK(!console.Exists(first + "-3"));
}

TEST(BootListLosesOnlyThePluginsLineWithEveryOtherLineEnd)
{
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx";
    const std::string ours = "/p.sprx";
    for (const std::string &list :
         {std::string(""), webman + "\r\n", webman + "\n", webman, webman + "\r\n/p.sprx.old\n"})
    {
        // Taking the line out takes away what adding it added; only a last line without its end
        // keeps the end it was given.
        const bool ended = list.empty() || list.back() == '\n';
        CHECK_EQUAL(ended ? list : list + "\r\n", WithoutBootLine(WithBootLine(list, ours), ours));
    }
    CHECK_EQUAL(webman + "\n", WithoutBootLine(webman + "\n/p.sprx \r\n", ours));
    CHECK_EQUAL(webman + "\r\n", WithoutBootLine("/p.sprx\r\n" + webman + "\r\n/p.sprx", ours));
    CHECK_EQUAL(std::string(""), WithoutBootLine("/p.sprx\r\n", ours));
    CHECK_EQUAL(std::string("/p.sprx.old\r\n/dev_hdd0/p.sprx\n"),
                WithoutBootLine("/p.sprx.old\r\n/dev_hdd0/p.sprx\n", ours));
}

TEST(LauncherComesOutOfTheBootListAndItsFileStaysForTheAppsDelete)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);

    const bool removed = RemoveLauncher(console, kLauncherPlace);

    CHECK(removed);
    CHECK(!LauncherInPlace(console, kLauncherPlace));
    CHECK_EQUAL(webman, console.Content(kLauncherPlace.bootList));
    CHECK(console.Exists(kLauncherPlace.bundled));
    CHECK(!console.Exists(kLauncherPlace.bootList + ".csu.bak"));
    CHECK(!console.Exists(kLauncherPlace.bootList + ".csu.new"));
}

TEST(LauncherRemovedAgainLeavesTheBootListAsItWas)
{
    TestConsole console;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    console.MakeDirectories(kLauncherData);
    console.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(console, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    CHECK(RemoveLauncher(console, kLauncherPlace));

    const bool removedAgain = RemoveLauncher(console, kLauncherPlace);

    CHECK(removedAgain);
    CHECK_EQUAL(webman, console.Content(kLauncherPlace.bootList));
}

TEST(LauncherAloneInTheBootListTakesTheListWithIt)
{
    TestConsole alone;
    alone.Put(kLauncherPlace.bundled, "plugin", kWritten);
    alone.MakeDirectories(kLauncherData);
    CHECK(SetUpLauncher(alone, kLauncherPlace, kSetUp) == LauncherSetup::Changed);

    const bool removed = RemoveLauncher(alone, kLauncherPlace);

    CHECK(removed);
    CHECK(!alone.Exists(kLauncherPlace.bootList));
}

TEST(LauncherRemovedWithNothingOfItLeftIsDone)
{
    TestConsole alone;
    alone.Put(kLauncherPlace.bundled, "plugin", kWritten);
    alone.MakeDirectories(kLauncherData);
    CHECK(SetUpLauncher(alone, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    CHECK(RemoveLauncher(alone, kLauncherPlace));

    const bool removedAgain = RemoveLauncher(alone, kLauncherPlace);

    CHECK(removedAgain);
}

TEST(LauncherStaysWhenItsBootListCannotBeWritten)
{
    TestConsole stuck;
    const std::string webman = "/dev_hdd0/plugins/webftp_server.sprx\r\n";
    stuck.Put(kLauncherPlace.bundled, "plugin", kWritten);
    stuck.MakeDirectories(kLauncherData);
    stuck.Put(kLauncherPlace.bootList, webman, kWritten);
    CHECK(SetUpLauncher(stuck, kLauncherPlace, kSetUp) == LauncherSetup::Changed);
    stuck.FailWritesIn("/dev_hdd0/boot_plugins.txt", 0);

    const bool removed = RemoveLauncher(stuck, kLauncherPlace);

    CHECK(!removed);
    CHECK_EQUAL(webman + kLauncherLine, stuck.Content(kLauncherPlace.bootList));
}

TEST(TheLauncherIsInPlaceOnlyWithItsFileAndItsBootLine)
{
    TestConsole console;
    CHECK(!LauncherInPlace(console, kLauncherPlace));
    console.Put(kLauncherPlace.bundled, "plugin", kWritten);
    CHECK(!LauncherInPlace(console, kLauncherPlace));
    console.Put(kLauncherPlace.bootList, "/dev_hdd0/plugins/webftp_server.sprx\r\n", kWritten);
    CHECK(!LauncherInPlace(console, kLauncherPlace));
    console.Put(kLauncherPlace.bootList, kLauncherPlace.bundled + "\n", kWritten);
    CHECK(LauncherInPlace(console, kLauncherPlace));
    console.Remove(kLauncherPlace.bundled);
    CHECK(!LauncherInPlace(console, kLauncherPlace));
}

TEST(OnlyTheAppsRequestsAreDeleted)
{
    TestConsole console;
    console.Put("/dev_hdd0/tmp/csu_launch", "launch", kWritten);
    console.Put("/dev_hdd0/tmp/csu_batch_ended_1", "", kWritten);
    console.Put("/dev_hdd0/tmp/wm_request", "webMAN", kWritten);
    CHECK(RemoveFilesNamed(console, "/dev_hdd0/tmp", "csu_", {}));
    CHECK(console.List("/dev_hdd0/tmp") == std::vector<std::string>{"wm_request"});
}

TEST(TheUninstallLeavesTheLaunchersStatesToTheLauncher)
{
    TestConsole console;
    // The uninstall's request is the launcher's to take, as its states are.
    const std::vector<std::string> states{CSU_LAUNCHER_STATE, CSU_PAD_STATE, CSU_LAUNCHER_LOADED,
                                          CSU_UNINSTALL_REQUEST};
    for (const std::string &state : states)
    {
        console.Put(state, "heap", kWritten);
    }
    console.Put(CSU_QUERY_OPEN, "heap", kWritten);
    console.Put(CSU_LAUNCH_REQUEST, "launch", kWritten);
    console.Put(CSU_NOTIFY_REQUEST, "notice", kWritten);
    CHECK(RemoveFilesNamed(console, CSU_TMP_DIRECTORY, CSU_TMP_PREFIX, states));
    for (const std::string &state : states)
    {
        CHECK(console.Exists(state));
    }
    CHECK(!console.Exists(CSU_QUERY_OPEN));
    CHECK(!console.Exists(CSU_LAUNCH_REQUEST));
    CHECK(!console.Exists(CSU_NOTIFY_REQUEST));
}

namespace
{
// The launcher's states the uninstall waits on, and how it waits.
const std::vector<std::string> kLauncherStates{CSU_LAUNCHER_STATE, CSU_PAD_STATE};
const unsigned int kTeardownPoll = 100000;
const unsigned int kTeardownTimeout = 10000000;

/** Puts the launcher's states on the console, as a launcher that runs keeps them. */
void PutLauncherStates(TestConsole &console)
{
    for (const std::string &state : kLauncherStates)
    {
        console.Put(state, "heap", kWritten);
    }
}
} // namespace

TEST(TheUninstallWaitsUntilTheLauncherDeletedItsStates)
{
    TestConsole console;
    PutLauncherStates(console);
    unsigned int sleeps = 0;
    // The launcher tears down within three looks, its pad state first.
    const auto tearDown = [&](unsigned int waited)
    {
        CHECK_EQUAL(kTeardownPoll, waited);
        ++sleeps;
        if (sleeps == 2)
        {
            console.Remove(CSU_PAD_STATE);
        }
        if (sleeps == 3)
        {
            console.Remove(CSU_LAUNCHER_STATE);
        }
    };

    const LauncherTeardown end = AwaitLauncherTeardown(console, true, kLauncherStates,
                                                       kTeardownPoll, kTeardownTimeout, tearDown);

    CHECK(end == LauncherTeardown::TornDown);
    CHECK_EQUAL(3u, sleeps);
}

TEST(TheUninstallDeletesTheLaunchersStatesItselfOnlyOnTimeout)
{
    TestConsole console;
    PutLauncherStates(console);
    unsigned int slept = 0;

    const LauncherTeardown end =
        AwaitLauncherTeardown(console, true, kLauncherStates, kTeardownPoll, kTeardownTimeout,
                              [&](unsigned int waited) { slept += waited; });

    CHECK(end == LauncherTeardown::TimedOut);
    CHECK_EQUAL(kTeardownTimeout, slept);
    for (const std::string &state : kLauncherStates)
    {
        CHECK(!console.Exists(state));
    }
}

TEST(TheUninstallWithNoLauncherRunningWaitsForNothingAndDeletesNothing)
{
    TestConsole console;
    console.Put(CSU_LAUNCHER_STATE, "heap", kWritten);
    unsigned int sleeps = 0;

    const LauncherTeardown end =
        AwaitLauncherTeardown(console, false, kLauncherStates, kTeardownPoll, kTeardownTimeout,
                              [&](unsigned int) { ++sleeps; });

    CHECK(end == LauncherTeardown::NoLauncher);
    CHECK_EQUAL(0u, sleeps);
    CHECK(console.Exists(CSU_LAUNCHER_STATE));
}

TEST(TheUninstallWaitsNoLookForALauncherThatToreDownBefore)
{
    TestConsole console;
    unsigned int sleeps = 0;

    const LauncherTeardown end =
        AwaitLauncherTeardown(console, true, kLauncherStates, kTeardownPoll, kTeardownTimeout,
                              [&](unsigned int) { ++sleeps; });

    CHECK(end == LauncherTeardown::TornDown);
    CHECK_EQUAL(0u, sleeps);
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

/**
 * Two games whose saves sort apart in every order. By title, newest first, the keys go: Alpha's
 * Zeta 0, Alpha's Beta 1, beta's Alpha 2.
 */
std::vector<XmbGame> SortableGames()
{
    return {
        XmbGame{"Alpha",
                "BLES00001",
                {ListedSave("BLES00001-A", "Alpha", "Zeta", false, "2026-03-01T10:00:00.000Z"),
                 ListedSave("BLES00001-B", "Alpha", "Beta", true, "2026-01-01T10:00:00.000Z")}},
        XmbGame{"beta",
                "BLUS00002",
                {ListedSave("BLUS00002-C", "beta", "Alpha", false, "2026-02-01T10:00:00.000Z")}}};
}
} // namespace

TEST(XmbViewIsReadFromTheLettersThePluginWrites)
{
    const XmbView newest = ParseXmbView("dt");
    CHECK(newest.sort == XmbSort::DateNewest && newest.group == XmbGroup::ByTitle);
    const XmbView title = ParseXmbView("ta\r\n");
    CHECK(title.sort == XmbSort::Title && title.group == XmbGroup::All);
    // A sort no longer offered, as an older launcher plugin kept it, is newest first; the group
    // stays.
    for (const char *text : {"oa", "sa", "xa"})
    {
        const XmbView view = ParseXmbView(text);
        CHECK(view.sort == XmbSort::DateNewest && view.group == XmbGroup::All);
    }
    const XmbView noGroup = ParseXmbView("tx");
    CHECK(noGroup.sort == XmbSort::Title && noGroup.group == XmbGroup::ByTitle);
    // A text of no letter known, or not of two, is the view before the user chose one.
    for (const char *text : {"", "d", "dta", "DT"})
    {
        const XmbView view = ParseXmbView(text);
        CHECK(view.sort == XmbSort::DateNewest && view.group == XmbGroup::ByTitle);
    }
}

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
                    "<String>/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/lists</String>") !=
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
                            "64 KB\tLine 1\\nLine 2\tBLES00001\n"),
                ListFile(lists, xmbRowsFile));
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

TEST(SizesAndTimesReadAsAPersonReadsThem)
{
    CHECK_EQUAL(std::string("3787 KB"), SizeText(3878400));
    CHECK_EQUAL(std::string("9999 KB"), SizeText(9999 * 1024 + 1023));
    CHECK_EQUAL(std::string("36 MB"), SizeText(38 * 1000 * 1000));
    // The console's own: day first, 12-hour clock, an hour east of UTC.
    const DateStyle console{DateOrder::DayMonthYear, true, 60};
    CHECK_EQUAL(std::string("14/11/2026  11:56 AM"),
                ShownTime("2026-11-14T10:56:21.672Z", console));
    CHECK_EQUAL(std::string("29/12/2023  6:19 PM"), ShownTime("2023-12-29T17:19:00.000Z", console));
    // Midnight and noon, and a date that local time moves to the next day, month and year.
    CHECK_EQUAL(std::string("1/1/2024  12:30 AM"), ShownTime("2023-12-31T23:30:00.000Z", console));
    CHECK_EQUAL(std::string("14/11/2026  12:05 PM"),
                ShownTime("2026-11-14T11:05:00.000Z", console));
    CHECK_EQUAL(
        std::string("2024/2/29  12:05"),
        ShownTime("2024-02-29T13:05:00.000Z", DateStyle{DateOrder::YearMonthDay, false, -60}));
    CHECK_EQUAL(
        std::string("12/31/2023  23:30"),
        ShownTime("2023-12-31T23:30:00.000Z", DateStyle{DateOrder::MonthDayYear, false, 0}));
    // A time not in Drive's form, or out of range, is shown as it is.
    CHECK_EQUAL(std::string("soon"), ShownTime("soon", console));
    CHECK_EQUAL(std::string("2026-13-45T99:99"), ShownTime("2026-13-45T99:99", console));
}

namespace
{
const char kForeignSave[] = "BLES00005-SAVE";
const char kOtherSavedataForResign[] = "/dev_hdd0/home/00000003/savedata";
const char kUsbSavedataForResign[] = "/dev_usb001/PS3/SAVEDATA";

// Whether StoreForeignSave() damages a signature of the save's PARAM.PFD.
const bool kDamaged = true;
const bool kSound = false;

/**
 * Puts a save of another console's user in the cloud, signed with a disc hash key of its game's
 * own.
 * @param damaged kDamaged when a signature of its PARAM.PFD is not to hold, else kSound
 */
void StoreForeignSave(Setup &setup, bool damaged)
{
    const std::string sfo = MakeSfo("Game Five", TestOwner(1, 'a', "0123456789abcdef"));
    std::string pfd = MakePfd(sfo, std::string(kIdpsSize, '\x11'), std::string(16, '\x77'), 3);
    if (damaged)
    {
        pfd[0x7B60] ^= 1;
    }
    setup.cloud.Store(
        TestCloudItem{std::string(kForeignSave) + ".tar", setup.rootId, octetMime,
                      MakeTar({{paramSfoName, sfo}, {paramPfdName, pfd}, {"DATA.BIN", "five"}})});
}
} // namespace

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

TEST(SaveCopiedToTheUserIsMadeThatUsers)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    StoreForeignSave(setup, kSound);
    setup.target = &kHere;
    {
        Browsing browsing(setup, setup.console);
        CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kSavedata, nullptr, &setup.registry,
                                                            false}) == Copied::Done);
    }
    SaveOwner owner;
    CHECK(ReadSfoOwner(
              setup.console.Content(std::string(kSavedata) + "/" + kForeignSave + "/PARAM.SFO"),
              owner) &&
          owner == kHere.owner);
}

TEST(SaveThatCannotBeMadeTheUsersIsNotCopiedToAUserButToAUsbDevice)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    setup.console.MakeDirectories(kOtherSavedataForResign);
    setup.console.MakeDirectories(kUsbSavedataForResign);
    StoreForeignSave(setup, kDamaged);
    setup.target = &kHere;
    Browsing browsing(setup, setup.console);
    // Neither to this user nor to another: the game might refuse a save left someone else's.
    CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kSavedata, nullptr, &setup.registry,
                                                        false}) == Copied::NotAllowed);
    CHECK(browsing.browser.Copy(
              kForeignSave, CopyPlace{kOtherSavedataForResign, &kHere, &setup.registry, false}) ==
          Copied::NotAllowed);
    CHECK(!setup.console.Exists(std::string(kSavedata) + "/" + kForeignSave));
    CHECK(!setup.console.Exists(std::string(kOtherSavedataForResign) + "/" + kForeignSave));
    CHECK(browsing.state.Find(kForeignSave) == nullptr);
    CHECK(setup.registry.folders.empty());
    // A USB device keeps saves as they are.
    CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kUsbSavedataForResign, nullptr,
                                                        &setup.registry, true}) == Copied::Done);
}

TEST(SaveIsNotCopiedToAUserWhoseIdsCannotBeReadButSyncedAsItIs)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    setup.console.MakeDirectories(kOtherSavedataForResign);
    StoreForeignSave(setup, kSound);
    {
        Browsing browsing(setup, setup.console);
        CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kOtherSavedataForResign, nullptr,
                                                            &setup.registry, false}) ==
              Copied::NotAllowed);
        CHECK(!setup.console.Exists(std::string(kOtherSavedataForResign) + "/" + kForeignSave));
        // Nor to this user, whose own ids cannot be read either.
        CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kSavedata, nullptr, &setup.registry,
                                                            false}) == Copied::NotAllowed);
        CHECK(!setup.console.Exists(std::string(kSavedata) + "/" + kForeignSave));
        CHECK(browsing.state.Find(kForeignSave) == nullptr && setup.registry.folders.empty());
        // Refused before the download: nothing was fetched for it.
        CHECK_EQUAL(0, setup.cloud.Downloads());
    }
    // The sync still downloads it as it is.
    setup.Run();
    CHECK_EQUAL(std::string("five"),
                setup.console.Content(std::string(kSavedata) + "/" + kForeignSave + "/DATA.BIN"));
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

TEST(BrowserDeletesFromTheCloudOnlyASaveTheConsoleHasNot)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    CHECK(browsing.browser.Remove("BLES00001-SAVE") == RemoveResult::OnConsole);
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
    setup.DeleteSave("BLES00001-SAVE");
    CHECK(browsing.browser.Remove("BLES00001-SAVE") == RemoveResult::Removed);
    CHECK(browsing.state.Find("BLES00001-SAVE") == nullptr);
    CHECK_EQUAL(std::string("BLUS00002-AUTO.tar\n"), setup.cloud.Tree(setup.rootId));
    CHECK_EQUAL(std::size_t(1), browsing.browser.Games().size());
    // Its base went with it, so the next sync has nothing to ask about it.
    setup.Run();
    CHECK(setup.display.questions.empty());
    CHECK(
        ShownResult("BLES00001-SAVE", RemoveResult::OnConsole).text.find("delete it there first") !=
        std::string::npos);
}

TEST(BrowserListsGamesByTrimmedNameAndSavesNewestFirst)
{
    Setup setup;
    setup.cloud.Store(TestCloudItem{"BLES00009-A.tar", setup.rootId, octetMime, MakeTar({})});
    setup.cloud.Store(TestCloudItem{"BLES00009-B.tar", setup.rootId, octetMime, MakeTar({})});
    setup.cloud.Store(TestCloudItem{"BLUS00008-SAVE.tar", setup.rootId, octetMime, MakeTar({})});
    // A byte order would put "  Zebra" before "apple"; a case-blind one by name puts it after.
    setup.cloud.SetDescription(setup.ArchiveId("BLES00009-A"), "  Zebra");
    setup.cloud.SetDescription(setup.ArchiveId("BLES00009-B"), "  Zebra");
    setup.cloud.SetDescription(setup.ArchiveId("BLUS00008-SAVE"), "apple");
    // The save that sorts last by name was stored last.
    setup.cloud.SetModified(setup.ArchiveId("BLES00009-A"), "2026-01-01T10:00:00.000Z");
    setup.cloud.SetModified(setup.ArchiveId("BLES00009-B"), "2026-02-01T10:00:00.000Z");
    setup.console.MakeDirectories(kSavedata);
    Browsing browsing(setup, setup.console);
    const std::vector<CloudGame> games = browsing.browser.Games();
    CHECK_EQUAL(std::size_t(2), games.size());
    if (games.size() == 2)
    {
        CHECK_EQUAL(std::string("apple (BLUS00008)"), games[0].label);
        CHECK_EQUAL(std::string("Zebra"), games[1].name);
        CHECK(games[1].saves == (std::vector<std::string>{"BLES00009-B", "BLES00009-A"}));
    }
}

namespace
{
const char kUsbSaves[] = "/dev_usb000/PS3/SAVEDATA";

/** Copies saves of the console's USB drive to the cloud, as Local Storage's Copy does. */
void UploadFromUsb(Setup &setup, TestConsole &on, const std::vector<std::string> &names)
{
    Browsing browsing(setup, on);
    for (const std::string &name : names)
    {
        CHECK(browsing.browser.UploadFrom(kUsbSaves, name) == Uploaded::Done);
    }
}

/** Puts a save, a PARAM.SFO and a data file, in a drive's save folder. */
void PutUsbSave(TestConsole &console, const char *folder, const std::string &name,
                const std::string &data)
{
    const std::string save = std::string(folder) + "/" + name;
    console.Put(save + "/PARAM.SFO", MakeSfo("Game"), kWritten);
    console.Put(save + "/DATA.BIN", data, kWritten);
}
} // namespace

TEST(UsbSavesAreUploadedKeptInTheCloudOnly)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    PutUsbSave(setup.console, kUsbSaves, "NPEB00003-USB", "usb");
    UploadFromUsb(setup, setup.console, {"NPEB00003-USB"});
    CHECK(setup.cloud.CloudOnly(setup.ArchiveId("NPEB00003-USB")));
    CHECK_EQUAL(CloudTime(kWritten), setup.cloud.Modified(setup.ArchiveId("NPEB00003-USB")));
    CHECK_EQUAL(std::string("usb"), setup.Archive("NPEB00003-USB")[0].content);
}

TEST(UsbSaveReplacesTheCloudsSaveOfItsNameInPlace)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::string id = setup.ArchiveId("BLES00001-SAVE");
    PutUsbSave(setup.console, kUsbSaves, "BLES00001-SAVE", "usb copy");
    UploadFromUsb(setup, setup.console, {"BLES00001-SAVE"});
    // The same file takes the new content, so the old one stays until the new one is whole.
    CHECK_EQUAL(id, setup.ArchiveId("BLES00001-SAVE"));
    CHECK_EQUAL(std::string("usb copy"), setup.Archive("BLES00001-SAVE")[0].content);
    // The user's own save of the name is not taken down over theirs by the next sync.
    const std::string own = setup.console.Content(std::string(kSave) + "/DATA.BIN");
    setup.Run();
    CHECK_EQUAL(own, setup.console.Content(std::string(kSave) + "/DATA.BIN"));
}

TEST(UsbSaveThatIsCopyProtectedIsNotUploaded)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    const std::string save = std::string(kUsbSaves) + "/NPEB00006-LOCK";
    setup.console.Put(save + "/PARAM.SFO",
                      MakeSfo(SaveTexts{"Game", std::string(), std::string()},
                              TestOwner(1, 'a', "0123456789abcdef"), 1),
                      kWritten);
    setup.console.Put(save + "/DATA.BIN", "locked", kWritten);
    Browsing browsing(setup, setup.console);
    CHECK(browsing.browser.UploadFrom(kUsbSaves, "NPEB00006-LOCK") == Uploaded::NotAllowed);
    CHECK(browsing.browser.UploadFrom(kUsbSaves, "NPEB00007-GONE") == Uploaded::Failed);
    CHECK_EQUAL(std::string("Game"), browsing.browser.TitleIn(kUsbSaves, "NPEB00006-LOCK"));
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
        CHECK(browsing.browser.Copy("NPEB00003-USB", CopyPlace{kSavedata, nullptr, &setup.registry,
                                                               false}) == Copied::Done);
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

namespace
{
const char kUsbDevice[] = "/dev_usb000";
const char kOtherSavedata[] = "/dev_hdd0/home/00000002/savedata";
const char kCopying[] = "Copying...\nPlease wait.";
const char kDeleting[] = "Deleting...\nPlease wait.";
const char kNotAllowed[] = "Copying of this saved data is not allowed.";
const char kSameName[] =
    "The data cannot be saved. There is saved data with the same name at the save destination.";

/**
 * A copy's or a delete's display that keeps what it was told, and stops as a script says: the user
 * asks to stop while the bar is at a given step, and answers the question from the script.
 */
class ScriptedBarDisplay : public BarDisplay
{
  public:
    void OpenBar(const std::string &message) override
    {
        messages.push_back(message);
        filled = 0;
    }
    void AdvanceBar(unsigned int points) override
    {
        filled += points;
        ++steps;
        stopAsked = stopAsked || steps == stopAtStep;
    }
    bool Cancelled() const override
    {
        return stopAsked;
    }
    void Resume() override
    {
        stopAsked = false;
        ++resumed;
    }
    Answer AskToStop(const std::string &question) override
    {
        questions.push_back(question);
        return answer;
    }
    Answer AskToReplace(const std::string &question) override
    {
        replaceQuestions.push_back(question);
        return replaceAnswer;
    }
    void ShowBarError(const std::string &message) override
    {
        errors.push_back(message);
    }
    void Close() override
    {
        closed = true;
    }

    /** The bar's step after which the user asks to stop; 0 for never. */
    unsigned int stopAtStep = 0;
    Answer answer = Answer::None;
    Answer replaceAnswer = Answer::None;
    std::vector<std::string> messages;
    std::vector<std::string> questions;
    std::vector<std::string> replaceQuestions;
    std::vector<std::string> errors;
    unsigned int filled = 0;
    unsigned int steps = 0;
    unsigned int resumed = 0;
    bool stopAsked = false;
    bool closed = false;
};

/** A batch read from the action file; its action is Delete and its list empty when refused. */
XmbBatch Batch(const std::string &action)
{
    XmbBatch batch{XmbBatchAction::Delete, std::string(), {}, {}};
    ReadXmbBatch(action, batch);
    return batch;
}

/** Whether a save folder is there with a file of a content. */
bool HasCopy(TestConsole &console, const std::string &savedata, const std::string &save,
             const std::string &content)
{
    return console.Content(savedata + "/" + save + "/DATA.BIN") == content;
}

const std::vector<std::string> kBothSaves{"BLES00001-SAVE", "BLUS00002-AUTO"};
} // namespace

TEST(XmbBatchesAreReadFromTheActionFileAndAnythingElseIsRefused)
{
    XmbBatch batch = Batch("copy:user:00000002\nBLES00001-SAVE\nBLUS00002-AUTO");
    CHECK(batch.action == XmbBatchAction::CopyToUser && batch.destination == "00000002");
    CHECK(batch.names == kBothSaves);
    batch = Batch("copy:usb:000\nBLES00001-SAVE");
    CHECK(batch.action == XmbBatchAction::CopyToUsb && batch.destination == "000");
    batch = Batch("delete\nBLES00001-SAVE\nBLUS00002-AUTO");
    CHECK(batch.action == XmbBatchAction::Delete && batch.names == kBothSaves);
    batch = Batch("upload\nBLES00001-SAVE\nBLUS00002-AUTO");
    CHECK(batch.action == XmbBatchAction::Upload && batch.destination.empty() &&
          batch.names == kBothSaves && batch.overwrites.empty());
    // A save the user chose to replace in the cloud is marked so; its name is the save's.
    batch = Batch("upload\n+BLES00001-SAVE\nBLUS00002-AUTO");
    CHECK(batch.names == kBothSaves &&
          batch.overwrites == std::vector<std::string>{"BLES00001-SAVE"});
    // A USB device's saves go up from it, named by its digits.
    batch = Batch("upload:usb:001\nBLES00001-SAVE");
    CHECK(batch.action == XmbBatchAction::Upload);
    CHECK_EQUAL(std::string("001"), batch.destination);
    const char *refused[] = {
        // An upload names its saves alone, of the same names as the others, from the user's own
        // saves or a USB device's of 3 digits.
        "upload", "upload:\nA", "upload:usb:00\nA", "upload:usb:0000\nA", "upload:usb:\nA",
        "upload:user:00000001\nA", "upload\n../A", "upload\nA\nA", "upload\nA\n+A", "upload\n+",
        "upload\n++A", "upload\n+../A",
        // Only an upload replaces a save of the same name.
        "delete\n+A", "copy:user:00000002\n+A", "copy:usb:000\n+A",
        // No save, or a first line of another form.
        "delete", "copy:user:00000002", "copy:user:0000002\nA", "copy:user:000000002\nA",
        "copy:user:0000000x\nA", "copy:usb:00\nA", "copy:usb:0001\nA", "move\nA",
        "delete:BLES00001-SAVE", "deleteall:BLES00001", "deleteall\nA", "copy:\nA",
        // A name with a path in it, an empty one, one of other characters, or one twice.
        "delete\n../BLES00001-SAVE", "delete\nBLES00001/SAVE", "delete\nA\n\nB", "delete\nA\r",
        "delete\nA B", "delete\nA\nA"};
    for (const char *action : refused)
    {
        if (ReadXmbBatch(action, batch))
        {
            ReportFailure(__FILE__, __LINE__, std::string("read: ") + action);
        }
    }
    // As the console names a save folder: at most 31 characters, capitals, digits, - and _.
    CHECK(ReadXmbBatch("delete\n" + std::string(31, 'A'), batch));
    CHECK(!ReadXmbBatch("delete\n" + std::string(32, 'A'), batch));
    CHECK(!ReadXmbBatch("delete\nbles00001-save", batch));
    // One save's delete is a batch of one, as its Delete and its game folder's write it.
    batch = Batch("delete\nBLES00001-SAVE");
    CHECK(batch.action == XmbBatchAction::Delete &&
          batch.names == std::vector<std::string>{"BLES00001-SAVE"});
}

TEST(XmbCopyGoesWhereTheUserOrTheUsbDeviceIs)
{
    TestConsole console;
    CHECK(MakeCopySavedata(console, Batch("copy:user:00000002\nA")).empty());
    CHECK(MakeCopySavedata(console, Batch("copy:usb:000\nA")).empty());
    CHECK(MakeCopySavedata(console, Batch("delete\nA")).empty());
    console.MakeDirectories("/dev_hdd0/home/00000002");
    console.MakeDirectories(kUsbDevice);
    CHECK_EQUAL(std::string(kOtherSavedata),
                MakeCopySavedata(console, Batch("copy:user:00000002\nA")));
    CHECK(console.Exists(kOtherSavedata));
    // The system makes PS3/SAVEDATA on a USB device it copies to.
    CHECK_EQUAL(std::string(kUsbSaves), MakeCopySavedata(console, Batch("copy:usb:000\nA")));
    CHECK(console.Exists(kUsbSaves));
}

TEST(XmbCopyToUsbTakesTheSavesAsTheyAreWithOneBar)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.console.MakeDirectories(kUsbSaves);
    // A target would make another user's copy theirs; a USB device's place has none.
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool copied = false;
    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, display, &copied);
    CHECK_EQUAL(std::string("Copy completed."), notice.text);
    CHECK(copied && !notice.problem);
    CHECK(display.messages == std::vector<std::string>{kCopying});
    CHECK_EQUAL(100u, display.filled);
    CHECK(display.closed && display.errors.empty() && display.questions.empty());
    CHECK(HasCopy(setup.console, kUsbSaves, "BLES00001-SAVE", "data-1"));
    CHECK(HasCopy(setup.console, kUsbSaves, "BLUS00002-AUTO", "data-2"));
    CHECK_EQUAL(setup.console.Content(std::string(kSave) + "/PARAM.SFO"),
                setup.console.Content(std::string(kUsbSaves) + "/BLES00001-SAVE/PARAM.SFO"));
    // The copies are no part of the user's sync.
    CHECK(setup.Run());
    CHECK_EQUAL(0, setup.cloud.Updates());
}

TEST(XmbCopyToAnotherUserMakesTheSavesThatUsersWithoutABaseOfTheirs)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    other.MakeDirectories(kOtherSavedata);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    const Notice notice =
        CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"},
                     CopyPlace{kOtherSavedata, &kHere, &setup.registry, false}, display);
    CHECK_EQUAL(std::string("Copy completed."), notice.text);
    SaveOwner owner;
    CHECK(ReadSfoOwner(other.Content(std::string(kOtherSavedata) + "/BLES00001-SAVE/PARAM.SFO"),
                       owner) &&
          owner == kHere.owner);
    CHECK(setup.registry.folders ==
          std::vector<std::string>{std::string(kOtherSavedata) + "/BLES00001-SAVE"});
    // This user's bases are this user's saves'.
    CHECK(browsing.state.Find("BLES00001-SAVE") == nullptr);
    CHECK(!other.Exists(std::string(kSavedata) + "/BLES00001-SAVE"));
}

TEST(XmbCopyToAUserWhoseIdsCannotBeReadRefusesEachSaveUnfetchedAndGoesOn)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const int fetchedBefore = setup.cloud.Downloads();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    other.MakeDirectories(kOtherSavedata);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    bool copied = true;
    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kOtherSavedata, nullptr, &setup.registry, false}, display, &copied);
    // Each save told, the next one tried all the same, as for any refusal.
    CHECK_EQUAL(2u, display.errors.size());
    CHECK(display.errors[0].find(kNotAllowed) != std::string::npos &&
          display.errors[1].find(kNotAllowed) != std::string::npos);
    CHECK(display.filled == 100 && !copied && notice.text.empty());
    CHECK_EQUAL(fetchedBefore, setup.cloud.Downloads());
    CHECK(!other.Exists(std::string(kOtherSavedata) + "/BLES00001-SAVE"));
}

TEST(XmbCopyToThisUserIsADownloadWithItsBase)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.target = &kHere;
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    bool copied = false;
    CopyXmbSaves(browsing.browser, {"BLUS00002-AUTO"},
                 CopyPlace{kSavedata, nullptr, &setup.registry, false}, display, &copied);
    CHECK(copied && HasCopy(other, kSavedata, "BLUS00002-AUTO", "data-2"));
    const SaveBase *base = browsing.state.Find("BLUS00002-AUTO");
    CHECK(base != nullptr && base->fileId == setup.ArchiveId("BLUS00002-AUTO"));
    CHECK(browsing.browser.Status("BLUS00002-AUTO") == SaveStatus::Same);
}

TEST(XmbCopyToThisUserThatFailsHalfwayLeavesNothingAndCanBeDoneAgain)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.target = &kHere;
    Browsing browsing(setup, other);
    const std::string folder = std::string(kSavedata) + "/BLES00001-SAVE";
    const CopyPlace here{kSavedata, nullptr, &setup.registry, false};
    // The disk fails after the first file of the save, which is written in the work directory.
    other.FailWritesIn(other.Scratch(), 1);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", here) == Copied::Failed);
    CHECK(!other.Exists(folder) && other.List(other.Scratch()).empty());
    CHECK(browsing.state.Find("BLES00001-SAVE") == nullptr && setup.registry.folders.empty());
    // Nothing of it refuses the next copy.
    other.FailWritesIn(std::string(), 0);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", here) == Copied::Done);
    CHECK(HasCopy(other, kSavedata, "BLES00001-SAVE", "data-1"));
}

TEST(XmbCopyRefusesASaveTheDestinationHasAndGoesOn)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    // User 2 has a save of the first name already; the copy never replaces it.
    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kOtherSavedata, &kHere, &setup.registry, false}, display);
    CHECK(display.errors ==
          std::vector<std::string>{std::string("Game One (BLES00001):\nBLES00001-SAVE\n\n") +
                                   kSameName});
    CHECK_EQUAL(std::string("other user"),
                setup.console.Content(std::string(kOtherSavedata) + "/BLES00001-SAVE/DATA.BIN"));
    CHECK(HasCopy(setup.console, kOtherSavedata, "BLUS00002-AUTO", "data-2"));
    CHECK_EQUAL(std::string("Copy completed."), notice.text);
    CHECK_EQUAL(100u, display.filled);
}

TEST(XmbCopyWhoseEverySaveIsRefusedEndsWithNothingMoreSaid)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool copied = true;
    const Notice notice =
        CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"},
                     CopyPlace{kOtherSavedata, &kHere, &setup.registry, false}, display, &copied);
    // User 2 has the save already: refused, not failed.
    CHECK(display.errors.size() == 1 && display.errors[0].find(kSameName) != std::string::npos);
    CHECK(notice.text.empty() && !copied && display.closed);
}

TEST(XmbCopyRefusesACopyProtectedSaveElsewhereButNotToThisUser)
{
    Setup setup;
    const SaveOwner owner = TestOwner(1, 'a', "0123456789abcdef");
    setup.console.Put(std::string(kSavedata) + "/BLES00003-LOCKED/PARAM.SFO",
                      MakeSfo(SaveTexts{"Locked", std::string(), std::string()}, owner, 1),
                      kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLES00003-LOCKED/DATA.BIN", "locked", kWritten);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    other.MakeDirectories(kUsbSaves);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    CopyXmbSaves(browsing.browser, {"BLES00003-LOCKED"},
                 CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, display);
    CHECK(display.errors.size() == 1 && display.errors[0].find(kNotAllowed) != std::string::npos);
    CHECK(!other.Exists(std::string(kUsbSaves) + "/BLES00003-LOCKED"));
    CHECK(setup.registry.folders.empty());
    // The user's own backup comes back to the user as the sync would bring it.
    setup.target = &kHere;
    Browsing own(setup, other);
    bool copied = false;
    CopyXmbSaves(own.browser, {"BLES00003-LOCKED"},
                 CopyPlace{kSavedata, nullptr, &setup.registry, false}, display, &copied);
    CHECK(copied && HasCopy(other, kSavedata, "BLES00003-LOCKED", "locked"));
}

TEST(XmbCopyStopsWhenTheUsbDeviceIsFull)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kUsbSaves);
    other.SetFreeBytes(4);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    bool copied = true;
    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, display, &copied);
    CHECK(display.errors ==
          std::vector<std::string>{"There is not enough free space on the USB device."});
    CHECK(notice.text.empty() && !copied && display.closed);
    CHECK(other.List(kUsbSaves).empty());
    // With room for both, both go.
    other.SetFreeBytes(1024 * 1024);
    CHECK_EQUAL(std::string("Copy completed."),
                CopyXmbSaves(browsing.browser, kBothSaves,
                             CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, display)
                    .text);
}

TEST(XmbCopyStopsAtAnErrorAndLeavesNoSaveBehind)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kOtherSavedata);
    Browsing browsing(setup, other);
    setup.cloud.DamageDownloads(true);
    ScriptedBarDisplay display;

    const Notice notice =
        CopyXmbSaves(browsing.browser, kBothSaves,
                     CopyPlace{kOtherSavedata, &kHere, &setup.registry, false}, display);

    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
    CHECK(notice.text.empty());
    CHECK(other.List(kOtherSavedata).empty());
    CHECK_EQUAL(0u, display.steps);
}

TEST(XmbCopyOfASaveThatCannotBeWrittenNeitherRegistersItNorLeavesItHalfThere)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kOtherSavedata);
    Browsing browsing(setup, other);
    const std::string gone = "/dev_hdd0/home/00000003/savedata";
    ScriptedBarDisplay unwritable;

    CopyXmbSaves(browsing.browser, kBothSaves, CopyPlace{gone, &kHere, &setup.registry, false},
                 unwritable);

    CHECK(unwritable.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
    CHECK(setup.registry.folders.empty());
    CHECK(!other.Exists(gone + "/BLES00001-SAVE"));
}

TEST(XmbCopyToAPlaceThatIsNotThereIsAnError)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    Browsing browsing(setup, other);
    ScriptedBarDisplay nowhere;

    CopyXmbSaves(browsing.browser, kBothSaves,
                 CopyPlace{std::string(), nullptr, &setup.registry, false}, nowhere);

    CHECK(nowhere.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
}

TEST(XmbCopyAsksBeforeItStopsAndGoesOnOnNo)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kUsbSaves);
    Browsing browsing(setup, other);
    ScriptedBarDisplay goOn;
    goOn.stopAtStep = 1;
    goOn.answer = Answer::No;
    CHECK_EQUAL(std::string("Copy completed."),
                CopyXmbSaves(browsing.browser, kBothSaves,
                             CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, goOn)
                    .text);
    CHECK(goOn.questions == std::vector<std::string>{"Do you want to cancel the copy operation?"});
    CHECK(goOn.resumed == 1 && goOn.filled == 100);
    CHECK(HasCopy(other, kUsbSaves, "BLUS00002-AUTO", "data-2"));

    TestConsole stopped;
    stopped.MakeDirectories(kUsbSaves);
    Browsing there(setup, stopped);
    ScriptedBarDisplay stop;
    stop.stopAtStep = 1;
    stop.answer = Answer::Yes;
    const Notice notice = CopyXmbSaves(there.browser, kBothSaves,
                                       CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, stop);
    // The save copied before the question stays; the rest is not copied, and nothing more said.
    CHECK(notice.text.empty() && stop.closed && stop.questions.size() == 1);
    CHECK(HasCopy(stopped, kUsbSaves, "BLES00001-SAVE", "data-1"));
    CHECK(!stopped.Exists(std::string(kUsbSaves) + "/BLUS00002-AUTO"));
}

TEST(XmbUploadCopiesTheUsersSavesToTheCloudWithBasesTheNextSyncKeeps)
{
    Setup setup;
    PutSaves(setup.console);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool uploaded = false;
    const Notice notice =
        UploadXmbSaves(browsing.browser, std::string(), kBothSaves, {}, display, &uploaded);
    CHECK_EQUAL(std::string(kUploaded), notice.text);
    CHECK(uploaded && display.closed && display.filled == 100 && display.errors.empty());
    CHECK(display.messages == std::vector<std::string>{kCopying});
    for (const std::string &name : kBothSaves)
    {
        const SaveBase *base = browsing.state.Find(name);
        CHECK(base != nullptr && !setup.ArchiveId(name).empty() &&
              base->fileId == setup.ArchiveId(name));
    }
    // The user's own saves, not kept in the cloud only: every console's sync takes them.
    CHECK(!setup.cloud.CloudOnly(setup.ArchiveId("BLES00001-SAVE")));
    // The next sync finds each save as its base: nothing to move, nothing to ask.
    const int creates = setup.cloud.Creates();
    const int updates = setup.cloud.Updates();
    const int downloads = setup.cloud.Downloads();
    setup.Run();
    CHECK_EQUAL(creates, setup.cloud.Creates());
    CHECK_EQUAL(updates, setup.cloud.Updates());
    CHECK_EQUAL(downloads, setup.cloud.Downloads());
    CHECK(setup.display.questions.empty());
}

TEST(XmbUploadReplacesTheCloudsSaveOfTheSameName)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::string id = setup.ArchiveId("BLES00001-SAVE");
    // Played on, as the user then copies it to the cloud from the XMB rather than syncing.
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    CHECK_EQUAL(std::string(kUploaded),
                UploadXmbSaves(browsing.browser, std::string(), {"BLES00001-SAVE"},
                               {"BLES00001-SAVE"}, display)
                    .text);
    CHECK_EQUAL(id, setup.ArchiveId("BLES00001-SAVE"));
    bool played = false;
    for (const TarFile &file : setup.Archive("BLES00001-SAVE"))
    {
        played = played || (file.name == "DATA.BIN" && file.content == "played on");
    }
    CHECK(played);
    const int updates = setup.cloud.Updates();
    setup.Run();
    CHECK_EQUAL(updates, setup.cloud.Updates());
    CHECK(setup.display.questions.empty());
}

TEST(XmbUploadRefusesACopyProtectedSaveAndGoesOn)
{
    Setup setup;
    const SaveOwner owner = TestOwner(1, 'a', "0123456789abcdef");
    setup.console.Put(std::string(kSavedata) + "/BLES00003-LOCKED/PARAM.SFO",
                      MakeSfo(SaveTexts{"Locked", std::string(), std::string()}, owner, 1),
                      kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLUS00002-AUTO/DATA.BIN", "data-2", kWritten);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool uploaded = false;
    const Notice notice =
        UploadXmbSaves(browsing.browser, std::string(), {"BLES00003-LOCKED", "BLUS00002-AUTO"}, {},
                       display, &uploaded);
    CHECK(display.errors.size() == 1 && display.errors[0].find(kNotAllowed) != std::string::npos &&
          display.errors[0].find("Locked") != std::string::npos);
    CHECK(setup.ArchiveId("BLES00003-LOCKED").empty());
    CHECK(!setup.ArchiveId("BLUS00002-AUTO").empty());
    CHECK(uploaded);
    CHECK_EQUAL(std::string(kUploaded), notice.text);
    CHECK(display.filled == 100);
    // Every save refused: nothing more said, as a copy whose every save was refused.
    ScriptedBarDisplay refused;
    CHECK(UploadXmbSaves(browsing.browser, std::string(), {"BLES00003-LOCKED"}, {}, refused)
              .text.empty());
}

TEST(XmbUploadAsksTheSystemsQuestionBeforeItReplacesASaveTheUserWasNotAskedOf)
{
    Setup setup;
    PutSaves(setup.console);
    // A single copy, or the cloud got the save after the XMB's lists were written: no page asked.
    setup.Run();
    const std::string id = setup.ArchiveId("BLES00001-SAVE");
    const std::string archive = setup.cloud.Items().at(id).content;
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played on", kChanged);
    setup.console.Put(std::string(kSavedata) + "/BLES00004-NEW/DATA.BIN", "new", kWritten);
    const char replace[] = "There is saved data with the same name at the save destination.\nDo "
                           "you want to overwrite it?";
    {
        // No, or the app closing: the cloud's save stays, the rest of the batch goes on.
        Browsing browsing(setup, setup.console);
        ScriptedBarDisplay display;
        display.replaceAnswer = Answer::No;
        bool uploaded = false;
        const Notice notice =
            UploadXmbSaves(browsing.browser, std::string(), {"BLES00001-SAVE", "BLES00004-NEW"}, {},
                           display, &uploaded);
        CHECK(display.replaceQuestions == std::vector<std::string>{replace});
        CHECK(display.errors.empty());
        CHECK_EQUAL(1, display.resumed);
        CHECK_EQUAL(id, setup.ArchiveId("BLES00001-SAVE"));
        CHECK(setup.cloud.Items().at(id).content == archive);
        CHECK(!setup.ArchiveId("BLES00004-NEW").empty());
        CHECK(uploaded);
        CHECK_EQUAL(std::string(kUploaded), notice.text);
        CHECK(display.filled == 100);
    }
    {
        // Yes: replaced in place, as the conflict page's Overwrite.
        Browsing browsing(setup, setup.console);
        ScriptedBarDisplay display;
        display.replaceAnswer = Answer::Yes;
        CHECK_EQUAL(
            std::string(kUploaded),
            UploadXmbSaves(browsing.browser, std::string(), {"BLES00001-SAVE"}, {}, display).text);
        CHECK_EQUAL(std::size_t(1), display.replaceQuestions.size());
        CHECK_EQUAL(id, setup.ArchiveId("BLES00001-SAVE"));
        CHECK(setup.cloud.Items().at(id).content != archive);
    }
}

TEST(XmbUploadFromAUsbDeviceAsksAsTheUsersAndKeepsItInTheCloudOnly)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.console.Put(std::string(kUsbSaves) + "/BLES00001-SAVE/PARAM.SFO", MakeSfo("Game"),
                      kWritten);
    setup.console.Put(std::string(kUsbSaves) + "/BLES00001-SAVE/DATA.BIN", "usb", kWritten);
    setup.console.Put(std::string(kUsbSaves) + "/NPEB00008-NEW/PARAM.SFO", MakeSfo("Game"),
                      kWritten);
    setup.console.Put(std::string(kUsbSaves) + "/NPEB00008-NEW/DATA.BIN", "new", kWritten);
    XmbBatch batch{XmbBatchAction::Delete, std::string(), {}, {}};
    CHECK(ReadXmbBatch("upload:usb:000\n+BLES00001-SAVE\nNPEB00008-NEW", batch));
    CHECK(batch.action == XmbBatchAction::Upload);
    CHECK_EQUAL(std::string("000"), batch.destination);
    CHECK_EQUAL(std::string(kUsbSaves), UploadSource(batch));
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    CHECK_EQUAL(std::string(kUploaded), UploadXmbSaves(browsing.browser, UploadSource(batch),
                                                       batch.names, batch.overwrites, display)
                                            .text);
    // Overwrite was chosen on the conflict page: nothing asked again.
    CHECK(display.replaceQuestions.empty());
    CHECK(setup.cloud.CloudOnly(setup.ArchiveId("NPEB00008-NEW")));
    CHECK(setup.cloud.CloudOnly(setup.ArchiveId("BLES00001-SAVE")));
    CHECK_EQUAL(std::string("usb"), setup.Archive("BLES00001-SAVE")[0].content);
    CHECK(!ReadXmbBatch("upload:usb:00\nNPEB00008-NEW", batch));
}

TEST(XmbUploadStopsAtASaveTheConsoleNoLongerHas)
{
    Setup setup;
    PutSaves(setup.console);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool uploaded = true;
    const Notice notice =
        UploadXmbSaves(browsing.browser, std::string(), {"BLES00009-GONE", "BLUS00002-AUTO"}, {},
                       display, &uploaded);
    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
    CHECK(notice.text.empty() && !uploaded && display.closed && display.steps == 0);
    CHECK(setup.ArchiveId("BLUS00002-AUTO").empty());
}

TEST(XmbUploadAsksBeforeItStopsAndKeepsWhatWent)
{
    Setup setup;
    PutSaves(setup.console);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay stop;
    stop.stopAtStep = 1;
    stop.answer = Answer::Yes;
    bool uploaded = false;
    const Notice notice =
        UploadXmbSaves(browsing.browser, std::string(), kBothSaves, {}, stop, &uploaded);
    CHECK(notice.text.empty() && stop.closed &&
          stop.questions == std::vector<std::string>{"Do you want to cancel the copy operation?"});
    CHECK(uploaded && !setup.ArchiveId(kBothSaves[0]).empty() &&
          setup.ArchiveId(kBothSaves[1]).empty());
}

TEST(XmbDeleteOfSeveralTrashesEachTheConsoleLacksAndAsksNothing)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    {
        // One on the console is kept, as the next sync would upload it again.
        setup.DeleteSave("BLUS00002-AUTO");
        Browsing here(setup, setup.console);
        bool changed = false;
        ScriptedBarDisplay display;
        const Notice mixed = DeleteXmbSaves(here.browser, kBothSaves, display, &changed);
        CHECK(changed);
        // Under the system's words and a bar, as the Saved Data Utility deletes several.
        CHECK(display.messages == std::vector<std::string>{kDeleting});
        CHECK(display.filled == 100 && display.closed && display.questions.empty());
        CHECK(display.errors.empty());
        // Not every save went, so the system's words would not be true: only the kept one is told.
        CHECK_EQUAL(std::string("BLES00001-SAVE is on this PS3; delete it there first, or the "
                                "next sync uploads it again."),
                    mixed.text);
        CHECK(mixed.system.empty() && !mixed.problem);
    }
    TestConsole other;
    other.MakeDirectories(kSavedata);
    Browsing there(setup, other);
    bool changed = false;
    ScriptedBarDisplay display;
    const Notice gone = DeleteXmbSaves(there.browser, {"BLES00001-SAVE"}, display, &changed);
    CHECK(changed && !gone.problem);
    // Every save went: only the system's "Delete completed.", as the Saved Data Utility ends one.
    CHECK_EQUAL(std::string("Delete completed."), gone.text);
    CHECK_EQUAL(std::string("{explore_plugin:msg_deleted}"), NotificationLine(gone));
    CHECK(setup.display.questions.empty());
    CHECK(setup.ArchiveId("BLES00001-SAVE").empty() && setup.ArchiveId("BLUS00002-AUTO").empty());
}

TEST(XmbDeleteOfSeveralStopsAtTheFirstErrorWithTheSystemsError)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    const std::vector<std::string> three{"BLES00001-SAVE", "BLUS00002-AUTO", "BLES00001-SAVE2"};
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE2.tar", setup.rootId, octetMime, MakeTar({})});
    {
        Browsing there(setup, other);
        // The second trash gets no answer.
        setup.cloud.FailTrashesAfter(1);
        ScriptedBarDisplay display;
        bool changed = false;
        const Notice notice = DeleteXmbSaves(there.browser, three, display, &changed);
        CHECK(display.errors ==
              std::vector<std::string>{"An error occurred during the delete operation."});
        // The save before the error stays gone, the one after it is not touched; nothing more
        // is said.
        CHECK(changed && display.closed && notice.text.empty() && notice.system.empty());
        CHECK(setup.ArchiveId("BLES00001-SAVE").empty());
        CHECK(!setup.ArchiveId("BLES00001-SAVE2").empty());
        CHECK_EQUAL(1u, display.steps);
    }
}

TEST(XmbDeleteOfAGameFolderKeepsWhatTheConsoleHasAndStopsAtAnError)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::vector<std::string> game{"BLES00001-SAVE", "BLES00001-SAVE2"};
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE2.tar", setup.rootId, octetMime, MakeTar({})});
    {
        // The game folder's Delete is a delete of its saves: the one this PS3 has is kept and told.
        Browsing here(setup, setup.console);
        ScriptedBarDisplay display;
        bool changed = false;
        const Notice notice = DeleteXmbSaves(here.browser, game, display, &changed);
        CHECK(changed && display.errors.empty() && display.filled == 100);
        CHECK(notice.text.find("BLES00001-SAVE is on this PS3") == 0);
        CHECK(!setup.ArchiveId("BLES00001-SAVE").empty());
        CHECK(setup.ArchiveId("BLES00001-SAVE2").empty());
    }
    // A trash that fails is the system's error, not a count that leaves it out.
    TestConsole other;
    other.MakeDirectories(kSavedata);
    Browsing there(setup, other);
    setup.cloud.FailTrashesAfter(0);
    ScriptedBarDisplay display;
    const Notice notice = DeleteXmbSaves(there.browser, {"BLES00001-SAVE"}, display);
    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the delete operation."});
    CHECK(notice.text.empty() && display.closed);
    CHECK(!setup.ArchiveId("BLES00001-SAVE").empty());
}

TEST(XmbDeleteOfSeveralKeepsASaveTheConsoleHasAndStillStopsAtAnError)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    const std::vector<std::string> three{"BLES00001-SAVE", "BLES00001-SAVE2", "BLES00001-SAVE3"};
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE2.tar", setup.rootId, octetMime, MakeTar({})});
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE3.tar", setup.rootId, octetMime, MakeTar({})});
    Browsing here(setup, setup.console);
    // The first trash, the second save's, gets no answer.
    setup.cloud.FailTrashesAfter(0);
    ScriptedBarDisplay display;
    const Notice notice = DeleteXmbSaves(here.browser, three, display);
    // The save the console has is kept and passed as in a delete that ends well; after the error
    // nothing more is said, as the system ends one.
    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the delete operation."});
    CHECK(notice.text.empty() && display.closed);
    CHECK_EQUAL(1u, display.steps);
    CHECK(!setup.ArchiveId("BLES00001-SAVE").empty() &&
          !setup.ArchiveId("BLES00001-SAVE3").empty());
}

TEST(DriveTrashAnswerNotFoundIsAFileOutOfTheCloudAndOnlyThere)
{
    CHECK(TrashLeftFileOut(200) && TrashLeftFileOut(204));
    // Deleted for good since the app listed it: out of the cloud all the same.
    CHECK(TrashLeftFileOut(kHttpNotFound));
    CHECK(!TrashLeftFileOut(403) && !TrashLeftFileOut(500) && !TrashLeftFileOut(-1));
    // To any other request, not found is no success.
    CHECK(!HttpSucceeded(kHttpNotFound) && HttpSucceeded(200) && !HttpSucceeded(301));
}

TEST(XmbDeleteOfSeveralCountsASaveGoneFromTheCloudAsDeletedAndGoesOn)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    const std::vector<std::string> three{"BLES00001-SAVE", "BLUS00002-AUTO", "BLES00001-SAVE2"};
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE2.tar", setup.rootId, octetMime, MakeTar({})});
    // Gone since the XMB listed it, before the app listed the cloud.
    setup.cloud.Delete(setup.ArchiveId("BLUS00002-AUTO"));
    Browsing there(setup, other);
    ScriptedBarDisplay display;
    bool changed = false;
    const Notice notice = DeleteXmbSaves(there.browser, three, display, &changed);
    CHECK(display.errors.empty() && display.filled == 100 && display.closed);
    CHECK(changed);
    CHECK_EQUAL(std::string("Delete completed."), notice.text);
    CHECK(setup.ArchiveId("BLES00001-SAVE").empty() && setup.ArchiveId("BLES00001-SAVE2").empty());
}

TEST(XmbDeleteCountsASaveDeletedForGoodAfterTheAppListedItAsDeleted)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    setup.cloud.Store(TestCloudItem{"BLES00001-SAVE3.tar", setup.rootId, octetMime, MakeTar({})});
    Browsing listed(setup, other);
    // Drive answers "not found" for it.
    setup.cloud.Delete(setup.ArchiveId("BLES00001-SAVE3"));
    ScriptedBarDisplay afterListing;
    bool changed = false;

    const Notice deleted =
        DeleteXmbSaves(listed.browser, {"BLES00001-SAVE3"}, afterListing, &changed);

    CHECK(afterListing.errors.empty());
    CHECK_EQUAL(std::string("Delete completed."), deleted.text);
}

TEST(XmbDeleteOfASaveGoneFromTheCloudThatThisPs3HasTellsItIsOnThePs3)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.cloud.Delete(setup.ArchiveId("BLES00001-SAVE"));
    Browsing here(setup, setup.console);
    ScriptedBarDisplay onConsole;
    bool changed = false;

    const Notice kept = DeleteXmbSaves(here.browser, {"BLES00001-SAVE"}, onConsole, &changed);

    // Told as a save the console has, as the next sync uploads it.
    CHECK(onConsole.errors.empty() && changed);
    CHECK_EQUAL(std::string("BLES00001-SAVE is on this PS3; delete it there first, or the "
                            "next sync uploads it again."),
                kept.text);
}

TEST(XmbDeleteOfOnlySavesGoneFromTheCloudIsDoneAndChangesTheLists)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    for (const std::string &name : kBothSaves)
    {
        setup.cloud.Delete(setup.ArchiveId(name));
    }
    Browsing again(setup, other);
    ScriptedBarDisplay goneOnly;
    bool changed = false;

    const Notice none = DeleteXmbSaves(again.browser, kBothSaves, goneOnly, &changed);

    // Deleted all the same, and the lists are to show them gone.
    CHECK(goneOnly.errors.empty() && changed);
    CHECK_EQUAL(std::string("Delete completed."), none.text);
}

TEST(XmbDeleteOfSeveralStopsOnTheBackButtonWithoutAQuestion)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    Browsing there(setup, other);
    ScriptedBarDisplay stop;
    stop.stopAtStep = 1;
    bool changed = false;
    const Notice notice = DeleteXmbSaves(there.browser, kBothSaves, stop, &changed);
    // As the system's: the save gone before the stop stays gone, and nothing more is said.
    CHECK(changed && stop.closed && stop.questions.empty());
    CHECK(notice.text.empty() && notice.system.empty());
    CHECK(setup.ArchiveId("BLES00001-SAVE").empty() && !setup.ArchiveId("BLUS00002-AUTO").empty());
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

TEST(AnActionForTheAppsOwnSaveIsRefused)
{
    XmbBatch batch;
    for (const char *first :
         {"delete", "upload", "upload:usb:000", "copy:user:00000002", "copy:usb:000"})
    {
        CHECK(ReadXmbBatch(std::string(first) + "\nBLES00001-SAVE", batch));
        CHECK(!ReadXmbBatch(std::string(first) + "\n" CSU_USER_SAVE_FOLDER, batch));
        CHECK(!ReadXmbBatch(std::string(first) + "\nBLES00001-SAVE\n" CSU_USER_SAVE_FOLDER, batch));
    }
}

TEST(TheUserSaveStagesWritesAndDeletesAndCommitsThemInOneWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    // A user who never signed in has no save.
    CHECK(save.Load() == SaveLoad::Missing);
    CHECK(save.Names().empty());
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    save.Write("MENU.XML", "menu", SaveFileKind::Plain);
    std::string content;
    CHECK(save.Read("MENU.XML", content) && content == "menu");
    CHECK_EQUAL(0, store.stores);
    CHECK(save.Commit());
    CHECK_EQUAL(1, store.stores);
    CHECK(store.kinds["STATE.DAT"] == SaveFileKind::Protected);
    CHECK(store.kinds["MENU.XML"] == SaveFileKind::Plain);
    // Nothing staged, or a file written as it is, is no write.
    save.Write("MENU.XML", "menu", SaveFileKind::Plain);
    save.Remove("GONE.XML");
    CHECK(save.Commit());
    CHECK_EQUAL(1, store.stores);
    // A file written, then deleted, is only deleted.
    save.Write("MENU.XML", "other", SaveFileKind::Plain);
    save.Remove("MENU.XML");
    CHECK(save.Commit());
    CHECK_EQUAL(2, store.stores);
    UserSave again(store);
    CHECK(again.Load() == SaveLoad::Loaded);
    CHECK(again.Names() == std::vector<std::string>{"STATE.DAT"});
}

TEST(TheUserSaveKeepsStagedWhatItCouldNotWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    store.failing = true;
    CHECK(!save.Commit());
    store.failing = false;
    CHECK(save.Commit());
    UserSave again(store);
    std::string content;
    CHECK(again.Load() == SaveLoad::Loaded && again.Read("STATE.DAT", content) &&
          content == "state");
}

TEST(TheSignInIsKeptProtectedInTheUsersSaveAndGoesWithTheListsAtTheSignOut)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    Config config;
    CHECK(!LoadConfig(save, config));
    config.refreshToken = "token";
    config.rootFolderId = "folder";
    SaveConfig(save, config);
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    CHECK(WriteUserXmbLists(save, MakeXmbLists(kXmbPlace, true, true, "", {}, kNewestByTitle)));
    CHECK(store.kinds[configFile] == SaveFileKind::Protected);
    UserSave loaded(store);
    loaded.Load();
    Config read;
    CHECK(LoadConfig(loaded, read) && read.refreshToken == "token" &&
          read.rootFolderId == "folder");
    // The sign-out deletes the sign-in and the lists in one write; the sync state stays.
    const int stores = store.stores;
    SaveConfig(loaded, Config());
    CHECK(RemoveUserXmbLists(loaded));
    CHECK_EQUAL(stores + 1, store.stores);
    CHECK(console.List(SaveFolder(console)) == std::vector<std::string>{"STATE.DAT"});
}

TEST(UserListsGoIntoTheUsersSaveAndOlderOnesLeaveItInTheSameWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    save.Write("M_OT.XML", "a view no longer offered", SaveFileKind::Plain);
    CHECK(save.Commit());
    const XmbLists lists = MakeXmbLists(kXmbPlace, true, true, "", SortableGames(), kNewestByTitle);
    const int stores = store.stores;
    CHECK(WriteUserXmbLists(save, lists));
    CHECK_EQUAL(stores + 1, store.stores);
    std::vector<std::string> expected{"STATE.DAT"};
    for (const XmbFile &file : lists.files)
    {
        expected.push_back(file.name);
        CHECK(store.kinds[file.name] == SaveFileKind::Plain);
        CHECK_EQUAL(file.content, console.Content(SaveFolder(console) + "/" + file.name));
    }
    std::vector<std::string> present = console.List(SaveFolder(console));
    std::sort(present.begin(), present.end());
    std::sort(expected.begin(), expected.end());
    CHECK(present == expected);
}

TEST(SignedOutListsAndTheFolderRowsFileGoToTheGameData)
{
    TestConsole console;
    CHECK(WriteXmbLists(console, kSignedOutPlace,
                        MakeXmbLists(kSignedOutPlace, false, true, "", {}, kNewestByTitle)));
    const std::string menu = console.Content(kSignedOutPlace.directory + xmbMenuFile);
    CHECK(menu.find("msg_signin") != std::string::npos);
    CHECK(menu.find("msg_signout") == std::string::npos);
    // Every list folder's path is as long, as the launcher plugin knows list folders by it.
    CHECK_EQUAL(kXmbPlace.directory.size(), kSignedOutPlace.directory.size());
    CHECK_EQUAL(std::size_t(CSU_LIST_DIR_LENGTH), kSignedOutPlace.directory.size());
    CHECK(WriteXmbFolder(console, kSignedOutPlace, CSU_CURRENT_DIR));
    const std::string folder = console.Content(kXmbPlace.sharedDirectory + xmbFolderFile);
    // The folder opens the menu where Cobra maps the logged-in user's lists or the signed-out ones.
    CHECK(folder.find("src=\"xmb://localhost/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/current/"
                      "MENU.XML#csu_menu_view\"") != std::string::npos);
    CHECK(folder.find("<String>Cloud Save Utility</String>") != std::string::npos);
    CHECK(TableHasIcon(folder, "csu_folder", kXmbPlace.folderIcon));
    // The account shows under the sign-out row: the folder row tells none.
    CHECK(folder.find("<Pair key=\"info") == std::string::npos);
    // The same file for every set of lists: the map tells which.
    CHECK_EQUAL(XmbFolderFile(kXmbPlace, CSU_CURRENT_DIR), folder);
    // Without Cobra, the set's own folder.
    CHECK(XmbFolderFile(kXmbPlace, kSignedOutPlace.directory)
              .find("src=\"xmb://localhost/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/signout/"
                    "MENU.XML#csu_menu_view\"") != std::string::npos);
}

TEST(EveryRunWritesEveryRowsScriptAndDeletesOnlyOthers)
{
    TestConsole console;
    const std::string scripts = kXmbPlace.scriptDirectory;
    console.Put(scripts + "csu_save_0.bat", "a row of older lists", kWritten);
    console.Put(scripts + "csu_sync.bat", "an older script", kWritten);
    CHECK(WriteXmbScripts(console, kXmbPlace));
    std::vector<std::string> present = console.List(scripts);
    std::sort(present.begin(), present.end());
    CHECK(present == (std::vector<std::string>{"csu_signin.bat", "csu_signout.bat", "csu_sync.bat",
                                               "csu_uninstall.bat"}));
    for (const XmbScript &script : XmbScripts())
    {
        CHECK_EQUAL(XmbScriptText(kXmbPlace, script),
                    console.Content(scripts + script.key + xmbScriptSuffix));
    }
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

TEST(AUserSavesFileWrittenAsItIsButOfAnotherKindIsAChange)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    save.Write("STATE.DAT", "state", SaveFileKind::Plain);
    CHECK(save.Commit());
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    CHECK(save.Commit());
    CHECK_EQUAL(2, store.stores);
    CHECK(store.kinds["STATE.DAT"] == SaveFileKind::Protected);
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    CHECK(save.Commit());
    CHECK_EQUAL(2, store.stores);
}

TEST(ASaveThatCouldNotBeReadCountsAsSignedOutAndTakesNoWrite)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    Config config;
    CHECK(KeepSignIn(save, config, "token"));
    const int stores = store.stores;
    // A failure the system does not call a broken save, as of the disk: the sign-in it may hold
    // is not this run's, and nothing of the run is written over it.
    store.loadFails = SaveLoad::Unknown;
    UserSave unread(store);
    CHECK(unread.Load() == SaveLoad::Unknown);
    Config none;
    CHECK(!LoadConfig(unread, none) && none.refreshToken.empty());
    unread.Write("STATE.DAT", "state", SaveFileKind::Protected);
    CHECK(!unread.Commit());
    CHECK(!KeepSignIn(unread, none, "other") && none.refreshToken.empty());
    CHECK_EQUAL(stores, store.stores);
    CHECK(console.List(SaveFolder(console)) == std::vector<std::string>{configFile});
    // A broken one is signed out too, and the next write makes it anew.
    store.loadFails = SaveLoad::Broken;
    UserSave broken(store);
    CHECK(broken.Load() == SaveLoad::Broken && broken.Names().empty());
    CHECK(KeepSignIn(broken, none, "other"));
    CHECK_EQUAL(stores + 1, store.stores);
}

TEST(ASignInOrOutTheSaveCannotKeepLeavesTheSaveAndTheSignInAsTheyWere)
{
    TestConsole console;
    FolderSaveStore store(console, SaveFolder(console));
    UserSave save(store);
    save.Load();
    Config config;
    store.failing = true;
    CHECK(!KeepSignIn(save, config, "token"));
    CHECK(config.refreshToken.empty() && !LoadConfig(save, config));
    // Nothing of it is left staged for a later write to keep.
    store.failing = false;
    save.Write("STATE.DAT", "state", SaveFileKind::Protected);
    CHECK(save.Commit());
    CHECK(console.List(SaveFolder(console)) == std::vector<std::string>{"STATE.DAT"});
    CHECK(KeepSignIn(save, config, "token") && config.refreshToken == "token");
    CHECK(WriteUserXmbLists(save, MakeXmbLists(kXmbPlace, true, true, "", {}, kNewestByTitle)));
    const std::vector<std::string> kept = console.List(SaveFolder(console));
    store.failing = true;
    CHECK(!ForgetSignIn(save, config));
    Config read;
    CHECK(config.refreshToken == "token" && LoadConfig(save, read) && read.refreshToken == "token");
    store.failing = false;
    const int stores = store.stores;
    CHECK(save.Commit());
    CHECK_EQUAL(stores, store.stores);
    CHECK(console.List(SaveFolder(console)) == kept);
    CHECK(ForgetSignIn(save, config) && config.refreshToken.empty());
    CHECK(console.List(SaveFolder(console)) == std::vector<std::string>{"STATE.DAT"});
}
