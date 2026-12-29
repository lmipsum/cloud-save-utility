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
#include "sync/SaveBrowser.h"
#include "sync/SyncState.h"
#include "ui/CloudSaveText.h"
#include "xmb/XmbCategory.h"

#include <cstddef>
#include <string>
#include <vector>

TEST(BrowserListsTheGamesWithTheirSaves)
{
    Setup setup;
    PutSaves(setup.console);
    setup.console.Put(std::string(kSavedata) + "/BLES00001-SAVE2/PARAM.SFO", MakeSfo("Game One"),
                      kWritten);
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
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own, ExistingSave::Keep) == Copied::Done);
    CHECK(setup.display.questions.empty());
    CHECK_EQUAL(std::string("data-1"), other.Content(std::string(kSave) + "/DATA.BIN"));
    // What was copied is the base, as after a sync.
    const SaveBase *base = browsing.state.Find("BLES00001-SAVE");
    CHECK(base != nullptr && base->fileId == setup.ArchiveId("BLES00001-SAVE"));
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own, ExistingSave::Keep) == Copied::Exists);
}

TEST(BrowserKeepsTheUsersSaveOfTheSameNameUnlessToReplaceIt)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played here", kChanged);
    setup.target = &kHere;
    Browsing browsing(setup, setup.console);
    const CopyPlace own{kSavedata, nullptr, &setup.registry, false};

    const Copied copied = browsing.browser.Copy("BLES00001-SAVE", own, ExistingSave::Keep);

    CHECK(copied == Copied::Exists);
    CHECK_EQUAL(std::string("played here"),
                setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    CHECK(setup.display.questions.empty());
}

TEST(BrowserReplacesTheUsersSaveOfTheSameNameWithTheCloudsAsItsBase)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "played here", kChanged);
    setup.target = &kHere;
    Browsing browsing(setup, setup.console);
    const CopyPlace own{kSavedata, nullptr, &setup.registry, false};

    const Copied copied = browsing.browser.Copy("BLES00001-SAVE", own, ExistingSave::Replace);

    CHECK(copied == Copied::Done);
    CHECK_EQUAL(std::string("data-1"), setup.console.Content(std::string(kSave) + "/DATA.BIN"));
    const SaveBase *base = browsing.state.Find("BLES00001-SAVE");
    CHECK(base != nullptr && base->fileId == setup.ArchiveId("BLES00001-SAVE"));
    CHECK(browsing.browser.Status("BLES00001-SAVE") == SaveStatus::Same);
    CHECK(setup.registry.folders == std::vector<std::string>{kSave});
}

TEST(BrowserNeverReplacesAnotherUsersSave)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    const std::string savedata = "/dev_hdd0/home/00000002/savedata";
    const std::string other = savedata + "/BLES00001-SAVE/DATA.BIN";
    setup.console.Put(other, "other user", kWritten);
    const CopyPlace otherUser{savedata, &kHere, &setup.registry, false};

    const Copied copied = browsing.browser.Copy("BLES00001-SAVE", otherUser, ExistingSave::Replace);

    CHECK(copied == Copied::Exists);
    CHECK_EQUAL(std::string("other user"), setup.console.Content(other));
}

TEST(BrowserRefusesAUsbCopyToAFolderThatIsNoUsbDevicesSavedata)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    const std::string elsewhere = "/dev_usb000/SAVES";
    setup.console.MakeDirectories(elsewhere);
    const CopyPlace usb{elsewhere, nullptr, &setup.registry, true};

    const Copied copied = browsing.browser.Copy("BLES00001-SAVE", usb, ExistingSave::Keep);

    CHECK(copied == Copied::Failed);
    CHECK(setup.console.List(elsewhere).empty());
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
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own, ExistingSave::Keep) == Copied::Done);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", own, ExistingSave::Keep) == Copied::Exists);
    CHECK(setup.registry.folders == std::vector<std::string>{kSave});

    TestConsole third;
    third.MakeDirectories(kSavedata);
    setup.cloud.DamageDownloads(true);
    CHECK(Browsing(setup, third).browser.Copy("BLES00001-SAVE", own, ExistingSave::Keep) ==
          Copied::Failed);
    CHECK(setup.registry.folders == std::vector<std::string>{kSave});
}

namespace
{
const char kOtherSavedataForResign[] = "/dev_hdd0/home/00000003/savedata";
const char kUsbSavedataForResign[] = "/dev_usb001/PS3/SAVEDATA";
} // namespace

TEST(SaveCopiedToTheUserIsMadeThatUsers)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    StoreForeignSave(setup, kSound);
    setup.target = &kHere;
    {
        Browsing browsing(setup, setup.console);
        CHECK(browsing.browser.Copy(kForeignSave,
                                    CopyPlace{kSavedata, nullptr, &setup.registry, false},
                                    ExistingSave::Keep) == Copied::Done);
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
    CHECK(browsing.browser.Copy(kForeignSave, CopyPlace{kSavedata, nullptr, &setup.registry, false},
                                ExistingSave::Keep) == Copied::NotAllowed);
    CHECK(browsing.browser.Copy(kForeignSave,
                                CopyPlace{kOtherSavedataForResign, &kHere, &setup.registry, false},
                                ExistingSave::Keep) == Copied::NotAllowed);
    CHECK(!setup.console.Exists(std::string(kSavedata) + "/" + kForeignSave));
    CHECK(!setup.console.Exists(std::string(kOtherSavedataForResign) + "/" + kForeignSave));
    CHECK(browsing.state.Find(kForeignSave) == nullptr);
    CHECK(setup.registry.folders.empty());
    // A USB device keeps saves as they are.
    CHECK(browsing.browser.Copy(kForeignSave,
                                CopyPlace{kUsbSavedataForResign, nullptr, &setup.registry, true},
                                ExistingSave::Keep) == Copied::Done);
}

TEST(SaveIsNotCopiedToAUserWhoseIdsCannotBeReadButSyncedAsItIs)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    setup.console.MakeDirectories(kOtherSavedataForResign);
    StoreForeignSave(setup, kSound);
    {
        Browsing browsing(setup, setup.console);
        CHECK(browsing.browser.Copy(
                  kForeignSave, CopyPlace{kOtherSavedataForResign, nullptr, &setup.registry, false},
                  ExistingSave::Keep) == Copied::NotAllowed);
        CHECK(!setup.console.Exists(std::string(kOtherSavedataForResign) + "/" + kForeignSave));
        // Nor to this user, whose own ids cannot be read either.
        CHECK(browsing.browser.Copy(kForeignSave,
                                    CopyPlace{kSavedata, nullptr, &setup.registry, false},
                                    ExistingSave::Keep) == Copied::NotAllowed);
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

TEST(BrowserDeletesFromTheCloudOnlyASaveTheConsoleHasNot)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    CHECK(browsing.browser.QueueRemove("BLES00001-SAVE", [](bool) {}) == RemoveQueued::OnConsole);
    CHECK_EQUAL(std::string(kFirstSyncTree), setup.cloud.Tree(setup.rootId));
    setup.DeleteSave("BLES00001-SAVE");
    CHECK(TrashedAlone(browsing.browser, "BLES00001-SAVE"));
    CHECK(browsing.state.Find("BLES00001-SAVE") == nullptr);
    CHECK_EQUAL(std::string("BLUS00002-AUTO.tar\n"), setup.cloud.Tree(setup.rootId));
    CHECK_EQUAL(std::size_t(1), browsing.browser.Games().size());
    // Its base went with it, so the next sync has nothing to ask about it.
    setup.Run();
    CHECK(setup.display.questions.empty());
}

TEST(BrowserTakesAFolderWithoutItsParamSfoForNoSave)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    setup.DeleteSave("BLES00001-SAVE");
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "half", kChanged);
    Browsing browsing(setup, setup.console);
    CHECK(browsing.browser.Status("BLES00001-SAVE") == SaveStatus::Missing);
    CHECK(browsing.browser.QueueUpload("BLES00001-SAVE", [](bool) {}) == UploadQueued::Missing);
    // As the plugin leaves a save without its PARAM.SFO out of what this PS3 keeps in the cloud.
    CHECK(TrashedAlone(browsing.browser, "BLES00001-SAVE"));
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

TEST(SavesOfAnotherFolderWaitUntilTheQueuedOnesHaveGone)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    const char kOtherUsbSaves[] = "/dev_usb001/PS3/SAVEDATA";
    PutUsbSave(setup.console, kUsbSaves, "NPEB00003-USB", "usb");
    PutUsbSave(setup.console, kOtherUsbSaves, "NPEB00004-USB", "other usb");
    Browsing browsing(setup, setup.console);
    bool stored = false;
    const auto done = [&stored](bool kept) { stored = kept; };
    CHECK(browsing.browser.QueueUploadFrom(kUsbSaves, "NPEB00003-USB", done) ==
          UploadQueued::Queued);
    // The queued save's archives are of its own folder until the queue has run.
    CHECK(browsing.browser.QueueUploadFrom(kOtherUsbSaves, "NPEB00004-USB", [](bool) {}) ==
          UploadQueued::OtherFolder);
    browsing.browser.RunQueue(CloudStorage::Stop());
    CHECK(stored && setup.ArchiveId("NPEB00004-USB").empty());
    CHECK_EQUAL(std::string("usb"), setup.Archive("NPEB00003-USB")[0].content);
    CHECK(StoredAlone(browsing.browser, "NPEB00004-USB", kOtherUsbSaves));
    CHECK_EQUAL(std::string("other usb"), setup.Archive("NPEB00004-USB")[0].content);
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
    CHECK(browsing.browser.QueueUploadFrom(kUsbSaves, "NPEB00006-LOCK", [](bool) {}) ==
          UploadQueued::NotAllowed);
    CHECK(browsing.browser.QueueUploadFrom(kUsbSaves, "NPEB00007-GONE", [](bool) {}) ==
          UploadQueued::Missing);
    CHECK_EQUAL(std::string("Game"), browsing.browser.TitleIn(kUsbSaves, "NPEB00006-LOCK"));
}
