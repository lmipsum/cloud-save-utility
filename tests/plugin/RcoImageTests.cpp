// SPDX-License-Identifier: GPL-3.0-or-later
// The save menu's reading of a system RCO's images on the PC: its RCO and GIM reader on a
// fixture RCO built here, of images of its own, with every malformed part read as no image.
#include "../Check.h"
#include "ZlibBytes.h"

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
void PutHalf(Bytes &bytes, std::uint32_t value)
{
    bytes.push_back(static_cast<std::uint8_t>(value >> 8));
    bytes.push_back(static_cast<std::uint8_t>(value));
}

void SetWord(Bytes &bytes, std::size_t at, std::uint32_t value)
{
    for (int i = 0; i < 4; ++i)
    {
        bytes[at + i] = static_cast<std::uint8_t>(value >> (24 - 8 * i));
    }
}

void SetHalf(Bytes &bytes, std::size_t at, std::uint32_t value)
{
    bytes[at] = static_cast<std::uint8_t>(value >> 8);
    bytes[at + 1] = static_cast<std::uint8_t>(value);
}

/** An image of the fixture: its label, its size, its rows' alignment, a seed for its pixels. */
struct Image
{
    std::string label;
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t alignment;
    std::uint8_t seed;

    std::uint32_t Pitch() const
    {
        return (width * 4 + alignment - 1) / alignment * alignment;
    }

    std::uint8_t Pixel(std::uint32_t x, std::uint32_t y, std::uint32_t channel) const
    {
        return static_cast<std::uint8_t>(seed + x * 3 + y * 5 + channel * 64);
    }
};

// Where the fixture's GIM image block and image header start.
const std::size_t kGimImageBlock = 0x30;
const std::size_t kGimHeader = 0x40;

/** A GIM of the image's RGBA pixels, laid out as the system's RCOs have theirs. */
Bytes Gim(const Image &image)
{
    const std::uint32_t pixels = image.Pitch() * image.height;
    const std::uint32_t total = 0x80 + pixels;
    Bytes gim = {'.', 'G', 'I', 'M', '1', '.', '0', '0', 0, 'P', 'S', 'P', 0, 0, 0, 0};
    // Each block: its id, its offset, and its next offset (the image block has no children).
    const std::uint32_t blocks[][2] = {{2, 0x10}, {3, 0x20}, {4, 0x30}};
    for (const auto &block : blocks)
    {
        PutHalf(gim, block[0]);
        PutHalf(gim, 0);
        PutWord(gim, total - block[1]);
        PutWord(gim, block[0] == 4 ? total - block[1] : 0x10);
        PutWord(gim, 0x10);
    }
    const std::uint32_t halves[] = {0x30, 0, 3, 0, image.width, image.height, 32, image.alignment,
                                    1,    2, 0, 0};
    for (std::uint32_t half : halves)
    {
        PutHalf(gim, half);
    }
    PutWord(gim, 0x30);
    PutWord(gim, 0x40);
    PutWord(gim, 0x40 + pixels);
    gim.resize(0x80, 0);
    for (std::uint32_t y = 0; y < image.height; ++y)
    {
        for (std::uint32_t x = 0; x < image.Pitch(); ++x)
        {
            gim.push_back(x < image.width * 4 ? image.Pixel(x / 4, y, x % 4) : 0xee);
        }
    }
    return gim;
}

/** A fixture RCO: its images, each GIM as Gim made it unless a test changes it. */
struct Fixture
{
    std::vector<Image> images;
    std::vector<Bytes> gims;
    // The image entries' format and compression, and changes to the first entry's packed and
    // unpacked sizes.
    std::uint32_t format = 5;
    std::uint32_t compression = 1;
    std::uint32_t extra_packed = 0;
    std::uint32_t extra_unpacked = 0;

    explicit Fixture(const std::vector<Image> &list) : images(list)
    {
        for (const Image &image : images)
        {
            gims.push_back(Gim(image));
        }
    }

    /**
     * The file: the header, the tree's compression words, the tree (an entry per image, the
     * pointers with a pointer of 0 first, the labels), then the images' data.
     */
    Bytes File() const
    {
        const std::uint32_t entries = 0xa4;
        const std::uint32_t entry_bytes = 0x3c;
        const std::uint32_t count = static_cast<std::uint32_t>(images.size());
        const std::uint32_t pointers = entries + entry_bytes * count;
        const std::uint32_t labels = pointers + 4 * (count + 1);
        Bytes tree;
        Bytes label_table;
        Bytes data;
        Bytes pointer_table;
        PutWord(pointer_table, 0);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            const Bytes packed = StoredZlib(gims[i]);
            PutWord(pointer_table, entries + entry_bytes * i);
            Bytes entry = {4, 1, 0, 0};
            PutWord(entry, static_cast<std::uint32_t>(label_table.size()));
            PutWord(entry, 0x28);
            PutWord(entry, entry_bytes);
            entry.resize(0x28, 0);
            PutHalf(entry, format);
            PutHalf(entry, compression);
            PutWord(entry, static_cast<std::uint32_t>(packed.size()) + (i == 0 ? extra_packed : 0));
            PutWord(entry, static_cast<std::uint32_t>(data.size()));
            PutWord(entry, 1);
            PutWord(entry,
                    static_cast<std::uint32_t>(gims[i].size()) + (i == 0 ? extra_unpacked : 0));
            tree.insert(tree.end(), entry.begin(), entry.end());
            label_table.insert(label_table.end(), images[i].label.begin(), images[i].label.end());
            label_table.push_back(0);
            data.insert(data.end(), packed.begin(), packed.end());
        }
        tree.insert(tree.end(), pointer_table.begin(), pointer_table.end());
        tree.insert(tree.end(), label_table.begin(), label_table.end());
        const Bytes packed_tree = StoredZlib(tree);
        Bytes file(0xa4, 0);
        SetWord(file, 0, 0x46525000);
        SetWord(file, 4, 0x130);
        SetWord(file, 3 * 4, 0x10);
        SetWord(file, 16 * 4, labels);
        SetWord(file, 17 * 4, static_cast<std::uint32_t>(label_table.size()));
        SetWord(file, 22 * 4, pointers);
        SetWord(file, 23 * 4, 4 * (count + 1));
        SetWord(file, 32 * 4, 0xb0 + static_cast<std::uint32_t>(packed_tree.size()));
        SetWord(file, 33 * 4, static_cast<std::uint32_t>(data.size()));
        PutWord(file, static_cast<std::uint32_t>(packed_tree.size()));
        PutWord(file, static_cast<std::uint32_t>(tree.size()));
        PutWord(file, 0);
        file.insert(file.end(), packed_tree.begin(), packed_tree.end());
        file.insert(file.end(), data.begin(), data.end());
        return file;
    }
};

// The sizes of the system's arrow and PS3 icon; the icon's 584-byte rows are padded to 592.
const Image kArrow = {"tex_backup_arrow", 228, 62, 16, 7};
const Image kIcon = {"item_tex_ps3_icon", 146, 146, 16, 99};

/** The file the source reads, and the blocks its allocator has out. */
struct Memory
{
    Bytes file;
    int blocks = 0;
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
