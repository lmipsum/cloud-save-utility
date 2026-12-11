// SPDX-License-Identifier: GPL-3.0-or-later
// The reading of a system RCO's images on the PC, the save menu's and the app's: the RCO and GIM
// reader on a fixture RCO of images of its own, with every malformed part read as no image.
#include "../Check.h"
#include "Dxt5Bytes.h"
#include "RcoFixture.h"

extern "C"
{
#include "rco_image.h"
}

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
// The sizes of the system's arrow and PS3 icon; the icon's 584-byte rows are padded to 592.
const Image kArrow = {"tex_backup_arrow", 228, 62, 16, 7};
const Image kIcon = {"item_tex_ps3_icon", 146, 146, 16, 99};

/** The file the source reads, and the blocks its allocator has out. */
struct Memory
{
    Bytes file;
    int blocks = 0;
    /** How many more blocks the allocator gives before it has no room; -1 for no end. */
    int room = -1;
};

// The memory the source's allocator counts in, as rco_source passes the allocator no data.
Memory *gMemory = nullptr;

int ReadMemory(void *file, std::uint32_t offset, void *buffer, std::uint32_t bytes)
{
    const Bytes &data = static_cast<Memory *>(file)->file;
    if (offset > data.size() || bytes > data.size() - offset)
    {
        return 0;
    }
    std::memcpy(buffer, data.data() + offset, bytes);
    return 1;
}

void *Allocate(std::uint32_t bytes)
{
    if (gMemory->room == 0)
    {
        return nullptr;
    }
    if (gMemory->room > 0)
    {
        --gMemory->room;
    }
    ++gMemory->blocks;
    return std::malloc(bytes);
}

void Release(void *block)
{
    --gMemory->blocks;
    std::free(block);
}

/** Reads the labels from the memory's file; the images, which the caller frees with Free. */
std::vector<rco_image> Read(Memory &memory, const std::vector<const char *> &labels,
                            std::size_t &read)
{
    gMemory = &memory;
    const rco_source source = {ReadMemory, Allocate, Release, &memory};
    std::vector<rco_image> images(labels.size());
    read = rco_image_read(&source, labels.data(), labels.size(), images.data());
    return images;
}

/** Frees the images; no block of the allocator may be left. */
void Free(Memory &memory, std::vector<rco_image> &images)
{
    const rco_source source = {ReadMemory, Allocate, Release, &memory};
    rco_image_free(&source, images.data(), images.size());
    CHECK_EQUAL(0, memory.blocks);
}

/** Whether an image read has the fixture image's size and pixels. */
bool Same(const rco_image &read, const Image &image)
{
    if (read.block == nullptr || read.width != image.width || read.height != image.height ||
        read.pitch != image.Pitch())
    {
        return false;
    }
    for (std::uint32_t y = 0; y < image.height; ++y)
    {
        for (std::uint32_t x = 0; x < image.width * 4; ++x)
        {
            if (read.pixels[y * read.pitch + x] != image.Pixel(x / 4, y, x % 4))
            {
                return false;
            }
        }
    }
    return true;
}

/** Reads the labels from a file and frees them; how many were read. */
std::size_t CountRead(const Bytes &file, const std::vector<const char *> &labels)
{
    Memory memory{file};
    std::size_t read = 0;
    std::vector<rco_image> images = Read(memory, labels, read);
    for (const rco_image &image : images)
    {
        CHECK(image.block != nullptr || image.pixels == nullptr);
    }
    Free(memory, images);
    return read;
}

/** Whether the arrow alone is read from a fixture of it, with its pixels. */
bool ReadsArrow(const Fixture &fixture)
{
    Memory memory{fixture.File()};
    std::size_t read = 0;
    std::vector<rco_image> images = Read(memory, {kArrow.label.c_str()}, read);
    const bool same = read == 1 && Same(images[0], kArrow);
    Free(memory, images);
    return same;
}
} // namespace

TEST(RcoImagesAreReadByLabel)
{
    const Fixture fixture({kIcon, kArrow});
    Memory memory{fixture.File()};
    std::size_t read = 0;
    std::vector<rco_image> images =
        Read(memory, {kArrow.label.c_str(), "tex_missing", kIcon.label.c_str()}, read);
    CHECK_EQUAL(2u, read);
    CHECK(Same(images[0], kArrow));
    CHECK(images[1].block == nullptr);
    CHECK(Same(images[2], kIcon));
    CHECK_EQUAL(592u, images[2].pitch);
    Free(memory, images);
}

TEST(RcoImageLabelMustMatchWhole)
{
    CHECK_EQUAL(0u, CountRead(Fixture({kArrow}).File(), {"tex_backup", "tex_backup_arrow_x"}));
}

TEST(RcoImageRefusesOtherFormats)
{
    Fixture fixture({kArrow});
    CHECK(ReadsArrow(fixture));
    fixture.format = 4;
    CHECK(!ReadsArrow(fixture));
    fixture.format = 5;
    fixture.compression = 0;
    CHECK(!ReadsArrow(fixture));
    // Each checked field of the GIM changed: its magic, its blocks' ids, its image's format,
    // order and bits per pixel.
    const std::size_t fields[] = {
        0, 2, 0x10, 0x20, 0x30, kGimHeader + 4, kGimHeader + 6, kGimHeader + 0xc};
    for (std::size_t at : fields)
    {
        Fixture changed({kArrow});
        changed.gims[0][at + 1] ^= 1;
        CHECK(!ReadsArrow(changed));
    }
    // The pixels' end short of the last row, no row alignment, an image block past the GIM.
    Fixture short_pixels({kArrow});
    SetWord(short_pixels.gims[0], kGimHeader + 0x20, 0x40 + kArrow.Pitch() * kArrow.height - 1);
    CHECK(!ReadsArrow(short_pixels));
    Fixture no_alignment({kArrow});
    SetHalf(no_alignment.gims[0], kGimHeader + 0xe, 0);
    CHECK(!ReadsArrow(no_alignment));
    Fixture past_block({kArrow});
    SetWord(past_block.gims[0], kGimImageBlock + 4, 0x100000);
    CHECK(!ReadsArrow(past_block));
}

TEST(RcoImageRefusesBrokenFiles)
{
    const Bytes file = Fixture({kArrow}).File();
    const std::vector<const char *> labels = {kArrow.label.c_str()};
    // The file cut anywhere.
    for (std::size_t length = 0; length < file.size(); length += 97)
    {
        CHECK_EQUAL(
            0u, CountRead(Bytes(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(length)),
                          labels));
    }
    // The header's magic, its compression, the image pointers past the tree, so many of them that
    // they run past it, the labels' size short of the label, the image data past the file, the
    // tree's unpacked size over its data's.
    const std::size_t tree_unpacked =
        file[0xa8] << 24 | file[0xa9] << 16 | file[0xaa] << 8 | file[0xab];
    const std::size_t words[][2] = {{0, 0x46525001},        {3, 0},  {22, 0x10000},
                                    {23, 0x40000000},       {17, 4}, {32, 0xfffff000},
                                    {42, tree_unpacked + 1}};
    for (const auto &word : words)
    {
        Bytes changed = file;
        SetWord(changed, word[0] * 4, static_cast<std::uint32_t>(word[1]));
        CHECK_EQUAL(0u, CountRead(changed, labels));
    }
    // An image's packed size past the image data; its unpacked size over its data's.
    Fixture past_data({kArrow});
    past_data.extra_packed = 1;
    CHECK(!ReadsArrow(past_data));
    Fixture over_unpacked({kArrow});
    over_unpacked.extra_unpacked = 1;
    CHECK(!ReadsArrow(over_unpacked));
}

TEST(RcoImageDecodesDxt5Blocks)
{
    // 6 x 5 pixels: two blocks across, two down, the edge ones overhanging; each its own colour.
    const std::uint16_t colours[] = {0xf800, 0x07e0, 0x001f, 0xffff};
    Bytes blocks;
    for (std::uint16_t colour : colours)
    {
        const Bytes block = Dxt5Block(255, 255, {}, colour, colour, {});
        blocks.insert(blocks.end(), block.begin(), block.end());
    }
    Fixture fixture({kArrow});
    fixture.gims[0] = GimOf(10, 8, 6, 5, 16, blocks);
    Memory memory{fixture.File()};
    std::size_t read = 0;
    std::vector<rco_image> images = Read(memory, {kArrow.label.c_str()}, read);
    CHECK_EQUAL(1u, read);
    CHECK_EQUAL(6u, images[0].width);
    CHECK_EQUAL(5u, images[0].height);
    CHECK_EQUAL(24u, images[0].pitch);
    const auto pixel = [&images](std::uint32_t x, std::uint32_t y)
    {
        const std::uint8_t *at = images[0].pixels + y * images[0].pitch + x * 4;
        return std::vector<std::uint8_t>(at, at + 4);
    };
    CHECK(pixel(3, 3) == std::vector<std::uint8_t>({255, 0, 0, 255}));
    CHECK(pixel(5, 0) == std::vector<std::uint8_t>({0, 255, 0, 255}));
    CHECK(pixel(0, 4) == std::vector<std::uint8_t>({0, 0, 255, 255}));
    CHECK(pixel(5, 4) == std::vector<std::uint8_t>({255, 255, 255, 255}));
    Free(memory, images);
}

TEST(RcoImageDecodesDxt5OnlyWithRoomForThePixels)
{
    Fixture fixture({kArrow});
    fixture.gims[0] = GimOf(10, 8, 4, 4, 16, Dxt5Block(255, 255, {}, 0xffff, 0xffff, {}));
    // Each allocation in turn fails; the last one is the decoded pixels' own.
    bool decoded = false;
    for (int room = 0; !decoded && room < 10; ++room)
    {
        Memory memory{fixture.File()};
        memory.room = room;
        std::size_t read = 0;
        std::vector<rco_image> images = Read(memory, {kArrow.label.c_str()}, read);
        decoded = read == 1;
        CHECK(decoded ? images[0].block != nullptr && images[0].pixels[3] == 255
                      : images[0].block == nullptr && images[0].pixels == nullptr &&
                            memory.blocks == 0);
        Free(memory, images);
    }
    CHECK(decoded);
}

TEST(RcoImageRefusesDxt5BlocksShortOfThePicture)
{
    Fixture fixture({kArrow});
    fixture.gims[0] = GimOf(10, 8, 6, 5, 16, Bytes(63, 0));
    CHECK_EQUAL(0u, CountRead(fixture.File(), {kArrow.label.c_str()}));
    // Pixels that decode to more than an image may inflate to: 512 x 512 is twice as many.
    fixture.gims[0] = GimOf(10, 8, 512, 512, 16, Bytes(512 * 512, 0));
    CHECK_EQUAL(0u, CountRead(fixture.File(), {kArrow.label.c_str()}));
    fixture.gims[0] = GimOf(10, 8, 256, 512, 16, Bytes(256 * 512, 0));
    CHECK_EQUAL(1u, CountRead(fixture.File(), {kArrow.label.c_str()}));
    // DXT5 with another bits a pixel.
    fixture.gims[0] = GimOf(10, 32, 6, 5, 16, Bytes(64, 0));
    CHECK_EQUAL(0u, CountRead(fixture.File(), {kArrow.label.c_str()}));
}
