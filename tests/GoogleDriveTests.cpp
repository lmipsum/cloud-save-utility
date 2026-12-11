// SPDX-License-Identifier: GPL-3.0-or-later
// GoogleDrive's queue on the PC: how a queued file goes, in one request or the resumable way, and
// what its callback is told when it cannot go at all.
#include "Check.h"
#include "FakeClock.h"
#include "FakeCurl.h"
#include "FakeSignIn.h"
#include "TestConsole.h"

#include "auth/GoogleDeviceAuth.h"
#include "drive/GoogleDrive.h"
#include "net/HttpClient.h"

#include <string>

namespace
{
/** What came of a queued file. */
struct Stored
{
    bool done = false;
    Json item;
};

/** Drive over the tests' curl, signed in with a token got before. */
struct Drive
{
    HttpClient http;
    GoogleDeviceAuth auth{http};
    GoogleDrive drive{http, auth, 2, TransferDisplay{[](const std::string &) {}, nullptr, [] {}}};

    Drive()
    {
        fakeClock.Reset();
        fakeSignIn.Reset();
        fakeCurl.Reset();
        auth.Refresh();
    }

    /** Queues a file whose content prepare makes in memory, or refuses to, and runs the queue. */
    Stored QueueInMemory(const std::string &path, const std::string &content, bool made)
    {
        Stored stored;
        drive.QueueFile(
            path,
            [content, made](FileToStore &file, ContentToStore &toStore)
            {
                file = FileToStore{.title = "save.tar", .parentId = "folder"};
                toStore.inMemory = true;
                toStore.data = content;
                return made;
            },
            [&stored](const Json &item)
            {
                stored.done = true;
                stored.item = item;
            });
        drive.RunQueue([] { return false; });
        return stored;
    }
};
} // namespace

TEST(AQueuedFileWhoseContentCannotBeMadeIsToldAsAFailedUpload)
{
    TestConsole console;
    Drive drive;
    const Stored stored =
        drive.QueueInMemory(console.Scratch() + "/save.tar", std::string(), false);
    CHECK(stored.done && !stored.item.Has("id"));
    CHECK(fakeCurl.sent.empty());
    CHECK(drive.drive.LastFailure() == Failure::LocalFile);
}

TEST(AQueuedFileMadeInMemoryLargerThanOneRequestGoesTheResumableWay)
{
    TestConsole console;
    Drive drive;
    const std::string path = console.Scratch() + "/save.tar";
    const std::string content(static_cast<std::size_t>(oneRequestBytes) + 1, 'x');
    // Drive refuses the session, which is enough to see which way the file went.
    fakeCurl.AddAnswer(400);
    const Stored stored = drive.QueueInMemory(path, content, true);
    CHECK(stored.done && !stored.item.Has("id"));
    CHECK_EQUAL(std::size_t{1}, fakeCurl.sent.size());
    CHECK(fakeCurl.sent[0].url.find("uploadType=resumable") != std::string::npos);
    // The upload reads the content from the file, written there first.
    CHECK(console.Content(path) == content);
}

TEST(AQueuedFileMadeInMemoryThatFitsGoesInOneRequest)
{
    TestConsole console;
    Drive drive;
    fakeCurl.AddAnswer(200, R"({"id":"stored"})");
    const Stored stored = drive.QueueInMemory(console.Scratch() + "/save.tar", "content", true);
    CHECK(stored.done && stored.item["id"].Str() == "stored");
    CHECK_EQUAL(std::size_t{1}, fakeCurl.sent.size());
    CHECK(fakeCurl.sent[0].url.find("uploadType=multipart") != std::string::npos);
    CHECK(fakeCurl.sent[0].body.find("content") != std::string::npos);
}
