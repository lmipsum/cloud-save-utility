// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The app's folder pictures drawn on the system's folder texture on the PC: their PNGs, the
 * folder's place and the cloud's look on them, and which of them the app writes.
 */
#include "../Check.h"
#include "../TestConsole.h"
#include "../shared/Dxt5Bytes.h"
#include "../shared/RcoFixture.h"
#include "image/Png.h"
#include "xmb/FolderIcons.h"

extern "C"
{
#include "inflate.h"
}

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
const char kRco[] = "/dev_flash/vsh/resource/explore_category_game.rco";
const char kTexture[] = "item_tex_plain_folder";
const char kIcon[] = "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/utility_folder.png";
const char kPackageIcon[] = "/dev_hdd0/game/CSUT00001/USRDIR/utility_folder.png";

/** A zlib stream of stored blocks: the bytes as they are, which inflate reads back. */
std::string Stored(const std::string &bytes)
{
    const Bytes stream = StoredZlib(Bytes(bytes.begin(), bytes.end()));
    return std::string(stream.begin(), stream.end());
}

std::uint32_t WordAt(const std::string &bytes, std::size_t at)
{
    std::uint32_t word = 0;
    for (std::size_t i = 0; i < 4; ++i)
    {
        word = (word << 8) | static_cast<std::uint8_t>(bytes[at + i]);
    }
    return word;
}

/**
 * A system folder texture: a box of the folder's grey, as large as the system's folder is,
 * with a transparent margin round it.
 */
Picture FolderTexture()
{
    Picture folder;
    folder.width = 200;
    folder.height = 140;
    folder.rgba.assign(std::size_t{folder.width} * folder.height * 4, 0);
    for (unsigned y = 3; y < 3 + 134; ++y)
    {
        for (unsigned x = 2; x < 2 + 195; ++x)
        {
            unsigned char *pixel = &folder.rgba[(y * folder.width + x) * 4];
            pixel[0] = pixel[1] = pixel[2] = 238;
            pixel[3] = 255;
        }
    }
    return folder;
}

// The Game column row's picture: its folder drawn from (20, 29), 88 pixels wide.
const FolderIcon kCutIcon = {kIcon, kPackageIcon, 128, 20, 29, 88, CloudLook::Cut};
// A picture as small as the tests of what is written need.
const FolderIcon kSmallIcon = {kIcon, kPackageIcon, 16, 0, 0, 16, CloudLook::Cut};

/** A pixel of a picture: its grey and its alpha. */
std::vector<unsigned> GreyAndAlpha(const Picture &picture, unsigned x, unsigned y)
{
    const unsigned char *pixel = &picture.rgba[(y * picture.width + x) * 4];
    return {pixel[0], pixel[3]};
}

/** An RCO of a texture of DXT5 blocks: 8 x 8 opaque white pixels. */
Bytes RcoOfWhiteFolder()
{
    Bytes blocks;
    for (int i = 0; i < 4; ++i)
    {
        const Bytes block = Dxt5Block(255, 255, {}, 0xffff, 0xffff, {});
        blocks.insert(blocks.end(), block.begin(), block.end());
    }
    Fixture fixture({Image{kTexture, 8, 8, 16, 0}});
    fixture.gims[0] = GimOf(10, 8, 8, 8, 16, blocks);
    return fixture.File();
}

void PutRco(TestConsole &console, const Bytes &rco)
{
    console.Put(kRco, std::string(rco.begin(), rco.end()), 1000);
}
} // namespace

TEST(PngHasItsHeaderItsRowsUnfilteredAndItsEnd)
{
    Picture picture;
    picture.width = 2;
    picture.height = 3;
    for (unsigned char i = 0; i < 24; ++i)
    {
        picture.rgba.push_back(i);
    }
    const std::string png = EncodePng(picture, Stored);
    CHECK(png.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0);
    CHECK_EQUAL(13u, WordAt(png, 8));
    CHECK(png.compare(12, 4, "IHDR") == 0);
    CHECK_EQUAL(2u, WordAt(png, 16));
    CHECK_EQUAL(3u, WordAt(png, 20));
    // 8 bits, RGBA; the standard's compression, filters, no interlace; the chunk's CRC-32.
    CHECK(png.compare(24, 5, std::string("\x08\x06\0\0\0", 5)) == 0);
    CHECK_EQUAL(0xb9eade81u, WordAt(png, 29));
    const std::uint32_t idat = WordAt(png, 33);
    CHECK(png.compare(37, 4, "IDAT") == 0);
    std::vector<std::uint8_t> rows(64);
    std::size_t inflated = 0;
    CHECK(zlib_inflate(reinterpret_cast<const std::uint8_t *>(png.data()) + 41, idat, rows.data(),
                       rows.size(), &inflated));
    CHECK_EQUAL(27u, inflated);
    for (unsigned y = 0; y < 3; ++y)
    {
        CHECK_EQUAL(0u, rows[y * 9]);
        for (unsigned i = 0; i < 8; ++i)
        {
            CHECK_EQUAL(y * 8 + i, rows[y * 9 + 1 + i]);
        }
    }
    const std::size_t end = 41 + idat + 4;
    CHECK_EQUAL(end + 12, png.size());
    CHECK_EQUAL(0u, WordAt(png, end));
    CHECK(png.compare(end + 4, 4, "IEND") == 0);
    CHECK_EQUAL(0xae426082u, WordAt(png, end + 8));
}

TEST(FolderIconHasTheFolderScaledIntoItsPlace)
{
    const Picture picture = DrawFolderIcon(FolderTexture(), kCutIcon);
    CHECK_EQUAL(128u, picture.width);
    CHECK_EQUAL(128u, picture.height);
    // 88 pixels for the folder's 195: its 134 come to 60.5, from (20, 29) to (108, 89.5).
    CHECK(GreyAndAlpha(picture, 21, 30) == std::vector<unsigned>({238, 255}));
    CHECK(GreyAndAlpha(picture, 107, 88) == std::vector<unsigned>({238, 255}));
    CHECK_EQUAL(0u, GreyAndAlpha(picture, 19, 50)[1]);
    CHECK_EQUAL(0u, GreyAndAlpha(picture, 108, 50)[1]);
    CHECK_EQUAL(0u, GreyAndAlpha(picture, 60, 28)[1]);
    CHECK_EQUAL(0u, GreyAndAlpha(picture, 60, 90)[1]);
    // The bottom row, half covered.
    CHECK_EQUAL(128u, GreyAndAlpha(picture, 60, 89)[1]);
}

TEST(FolderIconHasTheCloudCutOutOrPressedInWithALightRim)
{
    // The cloud's top circle's centre comes to (65, 62).
    const Picture cut = DrawFolderIcon(FolderTexture(), kCutIcon);
    CHECK_EQUAL(0u, GreyAndAlpha(cut, 65, 62)[1]);
    FolderIcon pressedIcon = kCutIcon;
    pressedIcon.cloud = CloudLook::Pressed;
    const Picture pressed = DrawFolderIcon(FolderTexture(), pressedIcon);
    CHECK(GreyAndAlpha(pressed, 65, 62) == std::vector<unsigned>({230, 150}));
    // Along the middle row, from the folder's left edge to the cloud: the rim's lighter grey than
    // the folder's (238), and in the pressed cloud the lip's darker grey than the cloud's (230).
    // Each is less than a pixel wide, so shows blended into its pixels.
    bool rim = false;
    bool lip = false;
    for (unsigned x = 21; x < 65; ++x)
    {
        rim = rim || (GreyAndAlpha(cut, x, 62)[0] > 238 && GreyAndAlpha(cut, x, 62)[1] > 0);
        lip = lip || (GreyAndAlpha(pressed, x, 62)[0] < 230 && GreyAndAlpha(pressed, x, 62)[1] > 0);
    }
    CHECK(rim);
    CHECK(lip);
    // The tail's tip, left of the cloud's body, at (37.7, 77.8): cut, with the rim round it.
    CHECK(GreyAndAlpha(cut, 38, 77)[1] < 255);
    CHECK(GreyAndAlpha(cut, 37, 77)[0] > 238);
}

TEST(RcoPictureIsReadAsRgbaRows)
{
    TestConsole console;
    PutRco(console, RcoOfWhiteFolder());
    Picture picture;
    CHECK(ReadRcoPicture(console, kRco, kTexture, picture));
    CHECK_EQUAL(8u, picture.width);
    CHECK_EQUAL(8u, picture.height);
    CHECK(picture.rgba == std::vector<unsigned char>(8 * 8 * 4, 255));
    CHECK(!ReadRcoPicture(console, kRco, "item_tex_missing", picture));
    CHECK(!ReadRcoPicture(console, "/dev_flash/vsh/resource/missing.rco", kTexture, picture));
}

TEST(FolderIconsAreWrittenOnlyWhenTheyChange)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/game/CSUT00001DATA/USRDIR");
    PutRco(console, RcoOfWhiteFolder());
    MakeFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored);
    Picture folder;
    CHECK(ReadRcoPicture(console, kRco, kTexture, folder));
    const std::string png = EncodePng(DrawFolderIcon(folder, kSmallIcon), Stored);
    CHECK(console.Content(kIcon) == png);
    // Drawn so already, it is left as it is; drawn otherwise, it is written anew.
    console.Put(kIcon, png, 1000);
    MakeFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored);
    FileStatus status;
    CHECK(console.Status(kIcon, status) && status.modified == 1000);
    console.Put(kIcon, "an older drawing", 1000);
    MakeFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored);
    CHECK(console.Content(kIcon) == png);
}

TEST(PngIsNoneWithoutItsRowsCompressed)
{
    Picture picture;
    picture.width = 1;
    picture.height = 1;
    picture.rgba.assign(4, 0);
    CHECK(EncodePng(picture, [](const std::string &) { return std::string(); }).empty());
    TestConsole console;
    PutRco(console, RcoOfWhiteFolder());
    console.Put(kPackageIcon, "the package's own", 1000);
    console.Put(kIcon, "an older drawing", 1000);
    MakeFolderIcons(console, kRco, kTexture, {kSmallIcon},
                    [](const std::string &) { return std::string(); });
    CHECK(console.Content(kIcon) == "the package's own");
}

TEST(FolderIconsAreThePackagesWithoutTheSystemsFolder)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/game/CSUT00001DATA/USRDIR");
    console.Put(kPackageIcon, "the package's own", 1000);
    MakeFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored);
    CHECK(console.Content(kIcon) == "the package's own");
    // A texture with no pixel to see.
    console.Put(kIcon, "an older drawing", 1000);
    Fixture fixture({Image{kTexture, 4, 4, 16, 0}});
    fixture.gims[0] = GimOf(3, 32, 4, 4, 16, Bytes(64, 0));
    PutRco(console, fixture.File());
    MakeFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored);
    CHECK(console.Content(kIcon) == "the package's own");
}

TEST(AFolderIconStaysAsItIsWithoutEitherPicture)
{
    TestConsole console;
    console.Put(kIcon, "an older drawing", 1000);

    MakeFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored);

    CHECK(console.Content(kIcon) == "an older drawing");
}

TEST(FolderIconsAreMadeAgainOnlyWhenTheFirmwareOrTheAppChanged)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/game/CSUT00001DATA/USRDIR");
    PutRco(console, RcoOfWhiteFolder());
    const char program[] = "/dev_hdd0/game/CSUT00001/USRDIR/EBOOT.BIN";
    console.Put(program, "version 1", 1000);
    const FolderIconStamp stamp{program, "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/icons.stamp"};
    RefreshFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored, stamp);
    const std::string png = console.Content(kIcon);
    CHECK(!png.empty() && console.Exists(stamp.file));
    // Made from the same: left as it is, however it reads.
    console.Put(kIcon, "left as it is", 1000);
    RefreshFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored, stamp);
    CHECK(console.Content(kIcon) == "left as it is");
    // A new app, a new firmware, or a picture gone: made again.
    console.Put(program, "version 2", 2000);
    RefreshFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored, stamp);
    CHECK(console.Content(kIcon) == png);
    console.Put(kIcon, "left as it is", 1000);
    PutRco(console, RcoOfWhiteFolder());
    console.Put(kRco, console.Content(kRco), 3000);
    RefreshFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored, stamp);
    CHECK(console.Content(kIcon) == png);
    console.Remove(kIcon);
    RefreshFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored, stamp);
    CHECK(console.Content(kIcon) == png);
    // Without the program's status nothing tells a change: made each time, with no stamp kept.
    console.Remove(program);
    console.Put(kIcon, "left as it is", 1000);
    RefreshFolderIcons(console, kRco, kTexture, {kSmallIcon}, Stored, stamp);
    CHECK(console.Content(kIcon) == png && !console.Exists(stamp.file));
}
