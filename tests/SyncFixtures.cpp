// SPDX-License-Identifier: GPL-3.0-or-later
#include "SyncFixtures.h"

#include "Check.h"

#include "sync/CloudStorage.h"
#include "sync/ParamPfd.h"
#include "sync/ParamSfo.h"

void PutSaves(TestConsole &console)
{
    console.Put(std::string(kSave) + "/PARAM.SFO", MakeSfo("Game One"), kWritten);
    console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kWritten);
    // A PARAM.SFO without a title: the save is named by its game's ID.
    console.Put("/dev_hdd0/home/00000001/savedata/BLUS00002-AUTO/PARAM.SFO", MakeSfo(""), kWritten);
    console.Put("/dev_hdd0/home/00000001/savedata/BLUS00002-AUTO/DATA.BIN", "data-2", kWritten);
    console.Put("/dev_hdd0/home/00000002/savedata/BLES00001-SAVE/DATA.BIN", "other user", kWritten);
    console.Put("/dev_hdd0/savedata/vmc/CARD1.VM2", "card", kWritten);
}

const SaveTarget kHere{TestOwner(2, 'b', ""), std::string(kIdpsSize, '\x22')};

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

void UploadFromUsb(Setup &setup, TestConsole &on, const std::vector<std::string> &names)
{
    Browsing browsing(setup, on);
    for (const std::string &name : names)
    {
        CHECK(StoredAlone(browsing.browser, name, kUsbSaves));
    }
}

bool StoredAlone(SaveBrowser &browser, const std::string &name, const std::string &folder)
{
    bool stored = false;
    const auto done = [&stored](bool kept) { stored = kept; };
    const UploadQueued queued = folder.empty() ? browser.QueueUpload(name, done)
                                               : browser.QueueUploadFrom(folder, name, done);
    browser.RunQueue(CloudStorage::Stop());
    return queued == UploadQueued::Queued && stored;
}

bool TrashedAlone(SaveBrowser &browser, const std::string &name)
{
    bool trashed = false;
    const RemoveQueued queued =
        browser.QueueRemove(name, [&trashed](bool done) { trashed = done; });
    browser.RunQueue(CloudStorage::Stop());
    return queued == RemoveQueued::Queued && trashed;
}

void PutUsbSave(TestConsole &console, const char *folder, const std::string &name,
                const std::string &data)
{
    const std::string save = std::string(folder) + "/" + name;
    console.Put(save + "/PARAM.SFO", MakeSfo("Game"), kWritten);
    console.Put(save + "/DATA.BIN", data, kWritten);
}
