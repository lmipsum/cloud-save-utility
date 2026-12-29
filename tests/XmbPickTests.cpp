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
#include "sync/SyncDisplay.h"
#include "sync/SyncState.h"
#include "sync/Tar.h"
#include "ui/Notice.h"
#include "xmb/XmbLists.h"
#include "xmb/XmbPick.h"
#include "xmb/XmbWrite.h"
#include "csu_paths.h"
#include "ui/CloudSaveText.h"

#include <cstddef>
#include <string>
#include <vector>

namespace
{
// Where the copies' notices say the saves went.
const char kWhere[] = "the USB device";
const char kOtherUser[] = "another user";

/** An upload's notice, with how many saves went. */
std::string UploadedNotice(std::size_t count)
{
    return SaveCount(count) + " copied to Cloud Storage.";
}
const char kUsbDevice[] = "/dev_usb000";
const char kOtherSavedata[] = "/dev_hdd0/home/00000002/savedata";
const char kCopying[] = "Copying...\nPlease wait.";
const char kDeleting[] = "Deleting...\nPlease wait.";
const char kNotAllowed[] = "Copying of this saved data is not allowed.";
const char kSameName[] =
    "The data cannot be saved. There is saved data with the same name at the save destination.";
const char kReplaceQuestion[] =
    "There is saved data with the same name at the save destination.\nDo you want to overwrite it?";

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
    ReadXmbBatch(action, kLoggedInUser, batch);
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
    // A copy replaces the logged-in user's save of a name, or a USB device's, as an upload does.
    batch = Batch("copy:user:00000001\n+BLES00001-SAVE\nBLUS00002-AUTO");
    CHECK(batch.action == XmbBatchAction::CopyToUser && batch.names == kBothSaves &&
          batch.overwrites == std::vector<std::string>{"BLES00001-SAVE"});
    batch = Batch("copy:usb:000\nBLES00001-SAVE\n+BLUS00002-AUTO");
    CHECK(batch.action == XmbBatchAction::CopyToUsb && batch.names == kBothSaves &&
          batch.overwrites == std::vector<std::string>{"BLUS00002-AUTO"});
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
        // Neither a delete nor a copy to another user replaces a save of the same name.
        "delete\n+A", "copy:user:00000002\n+A",
        // No save, or a first line of another form.
        "delete", "copy:user:00000002", "copy:user:0000002\nA", "copy:user:000000002\nA",
        "copy:user:0000000x\nA", "copy:usb:00\nA", "copy:usb:0001\nA", "move\nA",
        "delete:BLES00001-SAVE", "deleteall:BLES00001", "deleteall\nA", "copy:\nA",
        // A name with a path in it, an empty one, one of other characters, or one twice.
        "delete\n../BLES00001-SAVE", "delete\nBLES00001/SAVE", "delete\nA\n\nB", "delete\nA\r",
        "delete\nA B", "delete\nA\nA"};
    for (const char *action : refused)
    {
        if (ReadXmbBatch(action, kLoggedInUser, batch))
        {
            ReportFailure(__FILE__, __LINE__, std::string("read: ") + action);
        }
    }
    // As the console names a save folder: at most 31 characters, capitals, digits, - and _.
    CHECK(ReadXmbBatch("delete\n" + std::string(31, 'A'), kLoggedInUser, batch));
    CHECK(!ReadXmbBatch("delete\n" + std::string(32, 'A'), kLoggedInUser, batch));
    CHECK(!ReadXmbBatch("delete\nbles00001-save", kLoggedInUser, batch));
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
    const Notice notice = CopyXmbSaves(browsing.browser, kBothSaves, {},
                                       CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, kWhere,
                                       display, &copied);
    CHECK_EQUAL(std::string("2 saves copied to the USB device."), notice.text);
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
    const Notice notice = CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {},
                                       CopyPlace{kOtherSavedata, &kHere, &setup.registry, false},
                                       kOtherUser, display);
    CHECK_EQUAL(std::string("1 save copied to another user."), notice.text);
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
    const Notice notice = CopyXmbSaves(browsing.browser, kBothSaves, {},
                                       CopyPlace{kOtherSavedata, nullptr, &setup.registry, false},
                                       kWhere, display, &copied);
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
    CopyXmbSaves(browsing.browser, {"BLUS00002-AUTO"}, {},
                 CopyPlace{kSavedata, nullptr, &setup.registry, false}, kWhere, display, &copied);
    CHECK(copied && HasCopy(other, kSavedata, "BLUS00002-AUTO", "data-2"));
    const SaveBase *base = browsing.state.Find("BLUS00002-AUTO");
    CHECK(base != nullptr && base->fileId == setup.ArchiveId("BLUS00002-AUTO"));
    CHECK(browsing.browser.Status("BLUS00002-AUTO") == SaveStatus::Same);
}

namespace
{
/** A save of a name on a console, with a PARAM.SFO and a data file of a content. */
void PutSave(TestConsole &console, const std::string &savedata, const std::string &name,
             const std::string &content)
{
    console.Put(savedata + "/" + name + "/PARAM.SFO", MakeSfo("Game One"), kWritten);
    console.Put(savedata + "/" + name + "/DATA.BIN", content, kWritten);
}

/** Where the copies to the logged-in user's savedata go, as the copy's notice names it. */
const char kOwnWhere[] = "your saved data";

/** The bytes of a save folder's files. */
unsigned long long FolderBytes(TestConsole &console, const std::string &folder)
{
    unsigned long long bytes = 0;
    for (const std::string &file : console.List(folder))
    {
        bytes += console.Content(folder + "/" + file).size();
    }
    return bytes;
}
} // namespace

TEST(XmbCopyReplacesTheUsersSaveTheUserChoseToReplaceWithItsBase)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    PutSave(other, kSavedata, "BLES00001-SAVE", "played here");
    setup.target = &kHere;
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    const CopyPlace own{kSavedata, nullptr, &setup.registry, false};

    const Notice notice = CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {"BLES00001-SAVE"},
                                       own, kOwnWhere, display);

    CHECK_EQUAL(std::string("1 save copied to your saved data."), notice.text);
    CHECK(HasCopy(other, kSavedata, "BLES00001-SAVE", "data-1"));
    const SaveBase *base = browsing.state.Find("BLES00001-SAVE");
    CHECK(base != nullptr && base->fileId == setup.ArchiveId("BLES00001-SAVE"));
    CHECK(display.replaceQuestions.empty() && display.errors.empty());
}

TEST(XmbCopyAsksBeforeItReplacesAUsersSaveMadeSinceTheXmbAsked)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    PutSave(other, kSavedata, "BLES00001-SAVE", "played here");
    setup.target = &kHere;
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    display.replaceAnswer = Answer::Yes;
    const CopyPlace own{kSavedata, nullptr, &setup.registry, false};

    CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {}, own, kOwnWhere, display);

    CHECK(display.replaceQuestions == std::vector<std::string>{kReplaceQuestion});
    CHECK(HasCopy(other, kSavedata, "BLES00001-SAVE", "data-1"));
    CHECK(display.errors.empty());
}

TEST(XmbCopyKeepsAUsersSaveMadeSinceTheXmbAskedOnNoWithNothingMoreSaid)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    PutSave(other, kSavedata, "BLES00001-SAVE", "played here");
    setup.target = &kHere;
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    display.replaceAnswer = Answer::No;
    const CopyPlace own{kSavedata, nullptr, &setup.registry, false};

    const Notice notice = CopyXmbSaves(browsing.browser, kBothSaves, {}, own, kOwnWhere, display);

    CHECK(HasCopy(other, kSavedata, "BLES00001-SAVE", "played here"));
    CHECK(HasCopy(other, kSavedata, "BLUS00002-AUTO", "data-2"));
    CHECK(display.errors.empty());
    CHECK_EQUAL(std::string("1 save copied to your saved data."), notice.text);
}

TEST(XmbCopyToUsbReplacesASaveOnceItsCopyIsWholeAndLeavesNoWorkFolder)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    PutSave(other, kUsbSaves, "BLES00001-SAVE", "old");
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    const CopyPlace usb{kUsbSaves, nullptr, &setup.registry, true};

    CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {"BLES00001-SAVE"}, usb, kWhere, display);

    CHECK(HasCopy(other, kUsbSaves, "BLES00001-SAVE", "data-1"));
    CHECK(!other.Exists(kUsbWork));
    CHECK(display.errors.empty());
}

TEST(XmbCopyToUsbThatFailsHalfwayKeepsTheSaveItWasToReplaceWhole)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    PutSave(other, kUsbSaves, "BLES00001-SAVE", "old");
    other.FailWritesIn(kUsbWork, 1);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    const CopyPlace usb{kUsbSaves, nullptr, &setup.registry, true};

    CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {"BLES00001-SAVE"}, usb, kWhere, display);

    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
    CHECK(HasCopy(other, kUsbSaves, "BLES00001-SAVE", "old"));
    CHECK_EQUAL(MakeSfo("Game One"),
                other.Content(std::string(kUsbSaves) + "/BLES00001-SAVE/PARAM.SFO"));
    CHECK(!other.Exists(kUsbWork));
}

TEST(XmbCopyToUsbPutsASaveLeftAsideBackBeforeItsNextCopy)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    PutSave(other, kUsbSaves, "BLES00001-SAVE", "old");
    const std::string folder = std::string(kUsbSaves) + "/BLES00001-SAVE";
    const CopyPlace usb{kUsbSaves, nullptr, &setup.registry, true};
    {
        // The new folder cannot take the save's place, nor the save go back: it waits aside.
        other.FailRenamesTo(folder);
        Browsing browsing(setup, other);
        ScriptedBarDisplay display;
        CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {"BLES00001-SAVE"}, usb, kWhere,
                     display);
        CHECK(!other.Exists(folder));
    }
    other.FailRenamesTo(std::string());
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;

    CopyXmbSaves(browsing.browser, {"BLUS00002-AUTO"}, {}, usb, kWhere, display);

    CHECK(HasCopy(other, kUsbSaves, "BLES00001-SAVE", "old"));
    CHECK(HasCopy(other, kUsbSaves, "BLUS00002-AUTO", "data-2"));
    CHECK(!other.Exists(kUsbWork));
}

namespace
{
/**
 * Puts a USB device's save of the name of the cloud's BLES00001-SAVE, as large as the cloud's copy,
 * so that what that copy needs beside it is all of its bytes.
 * @return the save's bytes
 */
unsigned long long PutUsbSaveAsLargeAsTheClouds(TestConsole &console)
{
    PutSave(console, kUsbSaves, "BLES00001-SAVE", "data-0");
    return FolderBytes(console, std::string(kUsbSaves) + "/BLES00001-SAVE");
}
} // namespace

TEST(XmbCopyToUsbKeepsTheSaveItWasToReplaceWithoutRoomForTheWholeCopyBesideIt)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.SetFreeBytes(PutUsbSaveAsLargeAsTheClouds(other) - 1);
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    const CopyPlace usb{kUsbSaves, nullptr, &setup.registry, true};

    CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {"BLES00001-SAVE"}, usb, kWhere, display);

    CHECK(display.errors ==
          std::vector<std::string>{"There is not enough free space on the USB device."});
    CHECK(HasCopy(other, kUsbSaves, "BLES00001-SAVE", "data-0"));
    CHECK(!other.Exists(kUsbWork));
}

TEST(XmbCopyToUsbReplacesASaveWithRoomForTheWholeCopyBesideIt)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.SetFreeBytes(PutUsbSaveAsLargeAsTheClouds(other));
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    const CopyPlace usb{kUsbSaves, nullptr, &setup.registry, true};

    CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {"BLES00001-SAVE"}, usb, kWhere, display);

    CHECK(HasCopy(other, kUsbSaves, "BLES00001-SAVE", "data-1"));
    CHECK(display.errors.empty());
}

TEST(XmbCopyToUsbAsksBeforeItReplacesASaveMadeSinceTheXmbAsked)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    PutSave(other, kUsbSaves, "BLES00001-SAVE", "old");
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    display.replaceAnswer = Answer::Yes;
    const CopyPlace usb{kUsbSaves, nullptr, &setup.registry, true};

    CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {}, usb, kWhere, display);

    CHECK(display.replaceQuestions == std::vector<std::string>{kReplaceQuestion});
    CHECK(HasCopy(other, kUsbSaves, "BLES00001-SAVE", "data-1"));
    CHECK(!other.Exists(kUsbWork));
    CHECK(display.errors.empty());
}

TEST(XmbCopyToUsbKeepsASaveMadeSinceTheXmbAskedOnNoWithNothingMoreSaid)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    PutSave(other, kUsbSaves, "BLES00001-SAVE", "old");
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;
    display.replaceAnswer = Answer::No;
    const CopyPlace usb{kUsbSaves, nullptr, &setup.registry, true};

    const Notice notice = CopyXmbSaves(browsing.browser, kBothSaves, {}, usb, kWhere, display);

    CHECK(display.replaceQuestions == std::vector<std::string>{kReplaceQuestion});
    CHECK(HasCopy(other, kUsbSaves, "BLES00001-SAVE", "old"));
    CHECK(HasCopy(other, kUsbSaves, "BLUS00002-AUTO", "data-2"));
    CHECK(!other.Exists(kUsbWork));
    CHECK(display.errors.empty());
    CHECK_EQUAL(std::string("1 save copied to the USB device."), notice.text);
}

TEST(XmbCopyToUsbRefusedAfterASaveLeftAsideWentBackLeavesNoWorkFolder)
{
    Setup setup;
    PutSaves(setup.console);
    const SaveOwner owner = TestOwner(1, 'a', "0123456789abcdef");
    setup.console.Put(std::string(kSavedata) + "/BLES00003-LOCKED/PARAM.SFO",
                      MakeSfo(SaveTexts{"Locked", std::string(), std::string()}, owner, 1),
                      kWritten);
    setup.console.Put(std::string(kSavedata) + "/BLES00003-LOCKED/DATA.BIN", "locked", kWritten);
    setup.Run();
    TestConsole other;
    PutSave(other, kUsbSaves, "BLES00001-SAVE", "old");
    const std::string folder = std::string(kUsbSaves) + "/BLES00001-SAVE";
    const CopyPlace usb{kUsbSaves, nullptr, &setup.registry, true};
    {
        // The new folder cannot take the save's place, nor the save go back: it waits aside.
        other.FailRenamesTo(folder);
        Browsing browsing(setup, other);
        ScriptedBarDisplay display;
        CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {"BLES00001-SAVE"}, usb, kWhere,
                     display);
        CHECK(other.Exists(kUsbWork));
    }
    other.FailRenamesTo(std::string());
    Browsing browsing(setup, other);
    ScriptedBarDisplay display;

    CopyXmbSaves(browsing.browser, {"BLES00003-LOCKED"}, {}, usb, kWhere, display);

    CHECK(display.errors.size() == 1 && display.errors[0].find(kNotAllowed) != std::string::npos);
    CHECK(HasCopy(other, kUsbSaves, "BLES00001-SAVE", "old"));
    CHECK(!other.Exists(kUsbWork));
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
    CHECK(browsing.browser.Copy("BLES00001-SAVE", here, ExistingSave::Keep) == Copied::Failed);
    CHECK(!other.Exists(folder) && other.List(other.Scratch()).empty());
    CHECK(browsing.state.Find("BLES00001-SAVE") == nullptr && setup.registry.folders.empty());
    // Nothing of it refuses the next copy.
    other.FailWritesIn(std::string(), 0);
    CHECK(browsing.browser.Copy("BLES00001-SAVE", here, ExistingSave::Keep) == Copied::Done);
    CHECK(HasCopy(other, kSavedata, "BLES00001-SAVE", "data-1"));
}

TEST(XmbCopyRefusesASaveAnotherUserHasAndGoesOn)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    // User 2 has a save of the first name already: another user's save is never replaced.
    const Notice notice = CopyXmbSaves(browsing.browser, kBothSaves, {},
                                       CopyPlace{kOtherSavedata, &kHere, &setup.registry, false},
                                       kOtherUser, display);
    CHECK(display.errors ==
          std::vector<std::string>{std::string("Game One (BLES00001):\nBLES00001-SAVE\n\n") +
                                   kSameName});
    CHECK_EQUAL(std::string("other user"),
                setup.console.Content(std::string(kOtherSavedata) + "/BLES00001-SAVE/DATA.BIN"));
    CHECK(HasCopy(setup.console, kOtherSavedata, "BLUS00002-AUTO", "data-2"));
    CHECK_EQUAL(std::string("1 save copied to another user."), notice.text);
    CHECK_EQUAL(100u, display.filled);
    CHECK(display.replaceQuestions.empty());
}

TEST(XmbCopyWhoseEverySaveIsRefusedEndsWithNothingMoreSaid)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool copied = true;
    const Notice notice = CopyXmbSaves(browsing.browser, {"BLES00001-SAVE"}, {},
                                       CopyPlace{kOtherSavedata, &kHere, &setup.registry, false},
                                       kWhere, display, &copied);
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
    CopyXmbSaves(browsing.browser, {"BLES00003-LOCKED"}, {},
                 CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, kWhere, display);
    CHECK(display.errors.size() == 1 && display.errors[0].find(kNotAllowed) != std::string::npos);
    CHECK(!other.Exists(std::string(kUsbSaves) + "/BLES00003-LOCKED"));
    CHECK(setup.registry.folders.empty());
    // The user's own backup comes back to the user as the sync would bring it.
    setup.target = &kHere;
    Browsing own(setup, other);
    bool copied = false;
    CopyXmbSaves(own.browser, {"BLES00003-LOCKED"}, {},
                 CopyPlace{kSavedata, nullptr, &setup.registry, false}, kWhere, display, &copied);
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
    const Notice notice = CopyXmbSaves(browsing.browser, kBothSaves, {},
                                       CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, kWhere,
                                       display, &copied);
    CHECK(display.errors ==
          std::vector<std::string>{"There is not enough free space on the USB device."});
    CHECK(notice.text.empty() && !copied && display.closed);
    CHECK(other.List(kUsbSaves).empty());
    // With room for both, both go.
    other.SetFreeBytes(1024 * 1024);
    CHECK_EQUAL(std::string("2 saves copied to the USB device."),
                CopyXmbSaves(browsing.browser, kBothSaves, {},
                             CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, kWhere, display)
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

    const Notice notice = CopyXmbSaves(browsing.browser, kBothSaves, {},
                                       CopyPlace{kOtherSavedata, &kHere, &setup.registry, false},
                                       kOtherUser, display);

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

    CopyXmbSaves(browsing.browser, kBothSaves, {}, CopyPlace{gone, &kHere, &setup.registry, false},
                 kWhere, unwritable);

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

    CopyXmbSaves(browsing.browser, kBothSaves, {},
                 CopyPlace{std::string(), nullptr, &setup.registry, false}, kWhere, nowhere);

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
    CHECK_EQUAL(std::string("2 saves copied to the USB device."),
                CopyXmbSaves(browsing.browser, kBothSaves, {},
                             CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, kWhere, goOn)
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
    const Notice notice =
        CopyXmbSaves(there.browser, kBothSaves, {},
                     CopyPlace{kUsbSaves, nullptr, &setup.registry, true}, kWhere, stop);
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
    CHECK_EQUAL(UploadedNotice(2), notice.text);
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
    CHECK_EQUAL(UploadedNotice(1), UploadXmbSaves(browsing.browser, std::string(),
                                                  {"BLES00001-SAVE"}, {"BLES00001-SAVE"}, display)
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
    setup.console.Put(std::string(kSavedata) + "/BLUS00002-AUTO/PARAM.SFO", MakeSfo(""), kWritten);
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
    CHECK_EQUAL(UploadedNotice(1), notice.text);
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
    setup.console.Put(std::string(kSavedata) + "/BLES00004-NEW/PARAM.SFO", MakeSfo("Game Four"),
                      kWritten);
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
        CHECK_EQUAL(UploadedNotice(1), notice.text);
        CHECK(display.filled == 100);
    }
    {
        // Yes: replaced in place, as the conflict page's Overwrite.
        Browsing browsing(setup, setup.console);
        ScriptedBarDisplay display;
        display.replaceAnswer = Answer::Yes;
        CHECK_EQUAL(
            UploadedNotice(1),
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
    CHECK(ReadXmbBatch("upload:usb:000\n+BLES00001-SAVE\nNPEB00008-NEW", kLoggedInUser, batch));
    CHECK(batch.action == XmbBatchAction::Upload);
    CHECK_EQUAL(std::string("000"), batch.destination);
    CHECK_EQUAL(std::string(kUsbSaves), UploadSource(batch));
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    CHECK_EQUAL(UploadedNotice(2), UploadXmbSaves(browsing.browser, UploadSource(batch),
                                                  batch.names, batch.overwrites, display)
                                       .text);
    // Overwrite was chosen on the conflict page: nothing asked again.
    CHECK(display.replaceQuestions.empty());
    CHECK(setup.cloud.CloudOnly(setup.ArchiveId("NPEB00008-NEW")));
    CHECK(setup.cloud.CloudOnly(setup.ArchiveId("BLES00001-SAVE")));
    CHECK_EQUAL(std::string("usb"), setup.Archive("BLES00001-SAVE")[0].content);
    CHECK(!ReadXmbBatch("upload:usb:00\nNPEB00008-NEW", kLoggedInUser, batch));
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

TEST(XmbUploadOfSeveralSendsThemTogetherAndTheActionWritesTheUsersSaveOnce)
{
    Setup setup;
    PutSaves(setup.console);
    Browsing browsing(setup, setup.console);
    const int runs = setup.cloud.QueueRuns();
    const int stores = browsing.store.stores;
    ScriptedBarDisplay display;
    CHECK_EQUAL(UploadedNotice(2),
                UploadXmbSaves(browsing.browser, std::string(), kBothSaves, {}, display).text);
    CHECK_EQUAL(runs + 1, setup.cloud.QueueRuns());
    CHECK(display.filled == 100 && display.steps == 2);
    // The bases are staged with the lists the run writes next, in one write of the user's save.
    CHECK_EQUAL(stores, browsing.store.stores);
    browsing.state.Stage();
    WriteUserXmbLists(browsing.save, MakeXmbLists(kXmbPlace, true, true, "", {}, kNewestByTitle));
    CHECK(browsing.save.Commit());
    CHECK_EQUAL(stores + 1, browsing.store.stores);
}

TEST(XmbUploadOfASaveWhoseArchiveCannotBeMadeIsAnErrorThoughAnotherWent)
{
    Setup setup;
    PutSaves(setup.console);
    // A name longer than an archive's header holds: the save's archive cannot be made.
    const char kUnarchivable[] = "BLES00005-LONG";
    setup.console.Put(std::string(kSavedata) + "/" + kUnarchivable + "/" + std::string(120, 'A'),
                      "data-5", kWritten);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool uploaded = false;
    const Notice notice = UploadXmbSaves(browsing.browser, std::string(),
                                         {"BLES00001-SAVE", kUnarchivable}, {}, display, &uploaded);
    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
    CHECK(notice.text.empty() && uploaded && display.closed);
    CHECK(!setup.ArchiveId("BLES00001-SAVE").empty() && setup.ArchiveId(kUnarchivable).empty());
}

TEST(XmbUploadSendsTheSavesBeforeOneGoneFromTheConsoleThenStops)
{
    Setup setup;
    PutSaves(setup.console);
    Browsing browsing(setup, setup.console);
    ScriptedBarDisplay display;
    bool uploaded = false;
    const Notice notice = UploadXmbSaves(browsing.browser, std::string(),
                                         {"BLES00001-SAVE", "BLES00009-GONE", "BLUS00002-AUTO"}, {},
                                         display, &uploaded);
    CHECK(display.errors ==
          std::vector<std::string>{"An error occurred during the copy operation."});
    CHECK(notice.text.empty() && uploaded && display.closed);
    CHECK(!setup.ArchiveId("BLES00001-SAVE").empty() && setup.ArchiveId("BLUS00002-AUTO").empty());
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
        // The one that went is counted, the kept one named, in a dialog the user cannot miss.
        CHECK_EQUAL(
            std::string(
                "1 save deleted from Cloud Storage.\nThis PS3 has this save, so it stays in the "
                "cloud; delete it on this PS3 first, or the next sync uploads it "
                "again:\nBLES00001-SAVE"),
            mixed.text);
        CHECK(mixed.problem);
    }
    TestConsole other;
    other.MakeDirectories(kSavedata);
    Browsing there(setup, other);
    bool changed = false;
    ScriptedBarDisplay display;
    const Notice gone = DeleteXmbSaves(there.browser, {"BLES00001-SAVE"}, display, &changed);
    CHECK(changed && !gone.problem);
    // Every save went: only their count.
    CHECK_EQUAL(std::string("1 save deleted from Cloud Storage."), gone.text);
    CHECK(setup.display.questions.empty());
    CHECK(setup.ArchiveId("BLES00001-SAVE").empty() && setup.ArchiveId("BLUS00002-AUTO").empty());
}

TEST(XmbDeleteOfSeveralTrashesThemTogetherAndTheActionWritesTheUsersSaveOnce)
{
    Setup setup;
    PutSaves(setup.console);
    setup.Run();
    TestConsole other;
    other.MakeDirectories(kSavedata);
    Browsing there(setup, other);
    const int runs = setup.cloud.QueueRuns();
    const int stores = there.store.stores;
    ScriptedBarDisplay display;
    CHECK_EQUAL(std::string("2 saves deleted from Cloud Storage."),
                DeleteXmbSaves(there.browser, kBothSaves, display).text);
    CHECK_EQUAL(runs + 1, setup.cloud.QueueRuns());
    CHECK(display.filled == 100 && display.steps == 2);
    CHECK(setup.ArchiveId("BLES00001-SAVE").empty() && setup.ArchiveId("BLUS00002-AUTO").empty());
    CHECK_EQUAL(stores, there.store.stores);
    there.state.Stage();
    WriteUserXmbLists(there.save, MakeXmbLists(kXmbPlace, true, true, "", {}, kNewestByTitle));
    CHECK(there.save.Commit());
    CHECK_EQUAL(stores + 1, there.store.stores);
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
        CHECK(changed && display.closed && notice.text.empty());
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
        CHECK(notice.problem &&
              notice.text ==
                  "1 save deleted from Cloud Storage.\nThis PS3 has this save, so it stays in the "
                  "cloud; delete it on this PS3 first, or the next sync uploads it "
                  "again:\nBLES00001-SAVE");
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
    CHECK_EQUAL(std::string("3 saves deleted from Cloud Storage."), notice.text);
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
    CHECK_EQUAL(std::string("1 save deleted from Cloud Storage."), deleted.text);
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
    CHECK_EQUAL(std::string("This PS3 has this save, so it stays in the cloud; delete it on this "
                            "PS3 first, or the next sync uploads it again:\nBLES00001-SAVE"),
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
    CHECK_EQUAL(std::string("2 saves deleted from Cloud Storage."), none.text);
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
    CHECK(notice.text.empty());
    CHECK(setup.ArchiveId("BLES00001-SAVE").empty() && !setup.ArchiveId("BLUS00002-AUTO").empty());
}

TEST(AnActionForTheAppsOwnSaveIsRefused)
{
    XmbBatch batch;
    for (const char *first :
         {"delete", "upload", "upload:usb:000", "copy:user:00000002", "copy:usb:000"})
    {
        CHECK(ReadXmbBatch(std::string(first) + "\nBLES00001-SAVE", kLoggedInUser, batch));
        CHECK(!ReadXmbBatch(std::string(first) + "\n" CSU_USER_SAVE_FOLDER, kLoggedInUser, batch));
        CHECK(!ReadXmbBatch(std::string(first) + "\nBLES00001-SAVE\n" CSU_USER_SAVE_FOLDER,
                            kLoggedInUser, batch));
    }
}
