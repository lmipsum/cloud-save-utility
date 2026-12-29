// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "ContentDigest.h"
#include "SaveFiles.h"
#include "SyncFixtures.h"
#include "TestConsole.h"

#include "sync/CloudStorage.h"
#include "sync/Md5.h"
#include "sync/SaveArchives.h"
#include "sync/SaveScanner.h"

#include <cstddef>
#include <string>
#include <vector>

namespace
{
/** Bytes that are not one repeated, so a piece out of place shows. */
std::string Pattern(std::size_t size)
{
    std::string bytes(size, '\0');
    for (std::size_t i = 0; i < size; ++i)
    {
        bytes[i] = static_cast<char>(i % 251);
    }
    return bytes;
}

/** Uploads a save of the logged-in user's alone, as the XMB's copy to the cloud does. */
void UploadAlone(Setup &setup, const std::string &name)
{
    Browsing browsing(setup, setup.console);
    CHECK(StoredAlone(browsing.browser, name));
}
} // namespace

TEST(MdFiveIsWorkedOutAPieceAtATimeAsOfTheWholeBytes)
{
    // RFC 1321's own test values.
    CHECK_EQUAL(std::string("d41d8cd98f00b204e9800998ecf8427e"), ContentDigest(""));
    CHECK_EQUAL(std::string("900150983cd24fb0d6963f7d28e17f72"), ContentDigest("abc"));
    Md5 pieces;
    pieces.Update("a", 1);
    pieces.Update(std::string("bc"));
    CHECK_EQUAL(std::string("900150983cd24fb0d6963f7d28e17f72"), pieces.Hex());
}

TEST(ASaveThatFitsInOneRequestIsUploadedFromMemoryAsTheArchiveOnDiskWas)
{
    Setup setup;
    PutSaves(setup.console);
    // Larger than a piece the archive is read in, and not a whole number of blocks.
    const std::string big = Pattern(2 * 1024 * 1024 + 700);
    setup.console.Put(std::string(kSave) + "/BIG.DAT", big, kWritten);
    UploadAlone(setup, "BLES00001-SAVE");
    std::string data;
    std::string sfo;
    setup.console.Read(std::string(kSave) + "/DATA.BIN", data);
    setup.console.Read(std::string(kSave) + "/PARAM.SFO", sfo);
    const std::string archive = MakeTar({{"BIG.DAT", big}, {"DATA.BIN", data}, {"PARAM.SFO", sfo}});
    CHECK(setup.cloud.Items().at(setup.ArchiveId("BLES00001-SAVE")).content == archive);
    CHECK_EQUAL(0, setup.cloud.UploadsFromFiles());
    CHECK_EQUAL(0, setup.cloud.OversizedInMemory());
    // Nothing was written to the disk on the way.
    CHECK(setup.console.List(setup.console.Scratch()) == std::vector<std::string>{"save"});
    // The base takes the MD5 the cloud tells, which is the archive's.
    KeptState kept(setup.console);
    const SaveBase *base = kept.state.Find("BLES00001-SAVE");
    CHECK(base != nullptr && base->md5 == ContentDigest(archive));
}

TEST(ASaveLargerThanOneRequestIsUploadedFromItsArchiveOnDiskWhichThenGoes)
{
    Setup setup;
    setup.console.MakeDirectories(kSavedata);
    const std::string big = Pattern(static_cast<std::size_t>(oneRequestBytes));
    setup.console.Put(std::string(kSave) + "/BIG.DAT", big, kWritten);
    setup.console.Put(std::string(kSave) + "/DATA.BIN", "data-1", kWritten);
    const std::string sfo = MakeSfo("Game One");
    setup.console.Put(std::string(kSave) + "/PARAM.SFO", sfo, kWritten);
    UploadAlone(setup, "BLES00001-SAVE");
    CHECK(setup.cloud.Items().at(setup.ArchiveId("BLES00001-SAVE")).content ==
          MakeTar({{"BIG.DAT", big}, {"DATA.BIN", "data-1"}, {"PARAM.SFO", sfo}}));
    CHECK_EQUAL(1, setup.cloud.UploadsFromFiles());
    CHECK(setup.console.List(setup.console.Scratch()) == std::vector<std::string>{"save"});
}

TEST(AnArchivesMdFiveIsWorkedOutWithoutWritingIt)
{
    TestConsole console;
    PutSaves(console);
    const std::string big = Pattern(1024 * 1024 + 3);
    console.Put(std::string(kSave) + "/BIG.DAT", big, kWritten);
    TestCloud cloud;
    KeptState kept(console);
    RecordingRegistry registry;
    NoSyncDisplay display;
    const std::string work = console.Scratch() + "/work";
    console.MakeDirectories(work);
    SaveArchives archives(cloud, kept.state, console, registry, display, kSavedata, work, nullptr);
    const LocalSave save = SaveScanner(console, kSavedata).ScanSave("BLES00001-SAVE");
    CHECK_EQUAL(
        ContentDigest(MakeTar({{"BIG.DAT", big},
                               {"DATA.BIN", console.Content(std::string(kSave) + "/DATA.BIN")},
                               {"PARAM.SFO", console.Content(std::string(kSave) + "/PARAM.SFO")}})),
        archives.ArchiveMd5(save));
    CHECK(console.List(work).empty());
    // A file gone since the save was scanned: no MD5 to tell.
    console.Remove(std::string(kSave) + "/BIG.DAT");
    CHECK(archives.ArchiveMd5(save).empty());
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

TEST(ASaveAsideThatCannotGoBackAtTheStartStaysAsideAsItsOnlyCopy)
{
    TestConsole console;
    const std::string work = "/dev_hdd0/game/CSUT00001DATA/USRDIR/work/00000001";
    console.Put(work + "/BLES00001-SAVE.old/DATA.BIN", "data-1", kWritten);
    console.MakeDirectories(kSavedata);
    console.FailRenamesTo(kSave);

    CleanUpSaveWrites(console, kSavedata, work);

    CHECK_EQUAL(std::string("data-1"), console.Content(work + "/BLES00001-SAVE.old/DATA.BIN"));
    CHECK(!console.Exists(kSave));
}
