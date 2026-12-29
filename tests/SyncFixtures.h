// SPDX-License-Identifier: GPL-3.0-or-later
// What the tests of the sync, the save browser and the XMB's actions share: a cloud and the
// logged-in user's console as runs of the app see them, and the saves they start from.
#pragma once

#include "FolderSaveStore.h"
#include "SaveFiles.h"
#include "TestCloud.h"
#include "TestConsole.h"

#include "sync/Clock.h"
#include "sync/Resign.h"
#include "sync/SaveBrowser.h"
#include "sync/SaveRegistry.h"
#include "sync/Sync.h"
#include "sync/SyncDisplay.h"
#include "sync/SyncState.h"
#include "sync/Tar.h"
#include "sync/UserSave.h"

#include <cstddef>
#include <ctime>
#include <string>
#include <vector>

/** A display that keeps what the bars said, never asks to stop and answers from a script. */
class ScriptedDisplay : public SyncDisplay
{
  public:
    void SetText(ProgressBar bar, const std::string &text) override
    {
        ++barChanges;
        (bar == ProgressBar::Overall ? overallTexts : currentTexts).push_back(text);
    }
    void Reset(ProgressBar) override
    {
        ++barChanges;
    }
    void Advance(ProgressBar, unsigned int) override
    {
        ++barChanges;
    }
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
    /** How often a bar or its text changed, each change bringing the bars up. */
    int barChanges = 0;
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

/** The logged-in user of the tests' console, by the 8 digits of the user's home folder. */
const char kLoggedInUser[] = "00000001";
/** The logged-in user's save folder on the tests' console. */
const char kSavedata[] = "/dev_hdd0/home/00000001/savedata";
/** A save of the logged-in user's, which PutSaves() gives a PARAM.SFO and a data file. */
const char kSave[] = "/dev_hdd0/home/00000001/savedata/BLES00001-SAVE";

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

/**
 * Fills a console with the logged-in user's saves, one of them without a title, another user's
 * save of the same name, and a memory card.
 */
void PutSaves(TestConsole &console);

/** A user of a console whose ids could be read, whom saves are made to belong to. */
extern const SaveTarget kHere;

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
    /** The cloud id of the app's folder, which the saves' archives go in. */
    std::string rootId;
    /** Whom saves downloaded are made to belong to; null to leave them as they are. */
    const SaveTarget *target = nullptr;
    /** Whether the last run stopped as a save could not be put back (Sync::Lost()). */
    bool lost = false;

    Setup()
    {
        rootId = cloud.CreateFolder(driveFolderName, "root")["id"].Str();
    }

    /**
     * One run of the app on a console, with the state that console kept, which it keeps.
     * @param savedata the console's save folder of the logged-in user
     * @return what Sync::Run() returned
     */
    bool Run(TestConsole &on, const std::string &savedata)
    {
        KeptState kept(on);
        Sync sync(cloud, kept.state, on, registry, display, clock, rootId, savedata, on.Scratch(),
                  target);
        const bool ran = sync.Run();
        lost = sync.Lost();
        kept.state.Stage();
        kept.save.Commit();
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
        state.Stage();
        save.Commit();
    }
    Browsing(const Browsing &) = delete;
    Browsing &operator=(const Browsing &) = delete;

    FolderSaveStore store;
    UserSave save;
    SyncState state;
    SaveBrowser browser;
};

/** The save StoreForeignSave() puts in the cloud. */
const char kForeignSave[] = "BLES00005-SAVE";

/** StoreForeignSave()'s damaged: a signature of the save's PARAM.PFD does not hold. */
const bool kDamaged = true;
/** StoreForeignSave()'s damaged: every signature of the save's PARAM.PFD holds. */
const bool kSound = false;

/**
 * Puts a save of another console's user in the cloud, signed with a disc hash key of its game's
 * own.
 * @param damaged kDamaged when a signature of its PARAM.PFD is not to hold, else kSound
 */
void StoreForeignSave(Setup &setup, bool damaged);

/** The save folder of the console's first USB drive. */
const char kUsbSaves[] = "/dev_usb000/PS3/SAVEDATA";
/** Where a copy to the console's first USB drive writes a save before it takes its place. */
const char kUsbWork[] = "/dev_usb000/PS3/CSU_SAVE_WRITES";

/**
 * Copies saves of the console's USB drive to the cloud, as Local Storage's Copy does.
 * @param names the saves' folder names in kUsbSaves
 */
void UploadFromUsb(Setup &setup, TestConsole &on, const std::vector<std::string> &names);

/**
 * Queues one save for the cloud alone and runs the queue, as the XMB's copy of one save does.
 * @param name the save's folder name
 * @param folder the savedata folder it is in; empty for the user's own
 * @return whether it was queued and stored
 */
bool StoredAlone(SaveBrowser &browser, const std::string &name,
                 const std::string &folder = std::string());

/**
 * Queues one save's move to the cloud's trash alone and runs the queue.
 * @return whether it was queued and left the cloud
 */
bool TrashedAlone(SaveBrowser &browser, const std::string &name);

/**
 * Puts a save, a PARAM.SFO and a data file, in a drive's save folder.
 * @param folder the drive's save folder, such as kUsbSaves
 * @param data the data file's content
 */
void PutUsbSave(TestConsole &console, const char *folder, const std::string &name,
                const std::string &data);
