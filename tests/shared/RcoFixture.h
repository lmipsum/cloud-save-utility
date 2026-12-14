// SPDX-License-Identifier: GPL-3.0-or-later
// A fixture RCO file built in the tests, of images of their own, as the system's RCOs lay theirs
// out, for the tests of the RCO reader and of what the app reads with it.
#pragma once

#include "ZlibBytes.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/** Appends a big-endian halfword, as the RCO's and the GIM's are. */
inline void PutHalf(Bytes &bytes, std::uint32_t value)
{
    bytes.push_back(static_cast<std::uint8_t>(value >> 8));
    bytes.push_back(static_cast<std::uint8_t>(value));
}

/** Writes a big-endian word over the bytes at an offset. */
inline void SetWord(Bytes &bytes, std::size_t at, std::uint32_t value)
{
    for (int i = 0; i < 4; ++i)
    {
        bytes[at + i] = static_cast<std::uint8_t>(value >> (24 - 8 * i));
    }
}

/** Writes a big-endian halfword over the bytes at an offset. */
inline void SetHalf(Bytes &bytes, std::size_t at, std::uint32_t value)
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

    /** The bytes a row of RGBA pixels takes, padded to the alignment. */
    std::uint32_t Pitch() const
    {
        return (width * 4 + alignment - 1) / alignment * alignment;
    }

    /** A channel's byte of a pixel, made up from the seed so that every pixel differs. */
    std::uint8_t Pixel(std::uint32_t x, std::uint32_t y, std::uint32_t channel) const
    {
        return static_cast<std::uint8_t>(seed + x * 3 + y * 5 + channel * 64);
    }
};

/** Where the fixture's GIM image block starts. */
constexpr std::size_t kGimImageBlock = 0x30;
/** Where the fixture's GIM image header starts. */
constexpr std::size_t kGimHeader = 0x40;

/**
 * A GIM laid out as the system's RCOs have theirs.
 * @param format its image's format: 3 RGBA, 10 DXT5
 * @param bits its bits a pixel
 * @param alignment the bytes its rows are padded to
 * @param pixels the pixels' bytes, rows padded to the alignment for RGBA
 */
inline Bytes GimOf(std::uint32_t format, std::uint32_t bits, std::uint32_t width,
                   std::uint32_t height, std::uint32_t alignment, const Bytes &pixels)
{
    const std::uint32_t total = 0x80 + static_cast<std::uint32_t>(pixels.size());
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
    const std::uint32_t halves[] = {0x30, 0, format, 0, width, height, bits, alignment, 1, 2, 0, 0};
    for (std::uint32_t half : halves)
    {
        PutHalf(gim, half);
    }
    PutWord(gim, 0x30);
    PutWord(gim, 0x40);
    PutWord(gim, 0x40 + static_cast<std::uint32_t>(pixels.size()));
    gim.resize(0x80, 0);
    gim.insert(gim.end(), pixels.begin(), pixels.end());
    return gim;
}

/** A GIM of the image's RGBA pixels, its rows padded with 0xee. */
inline Bytes Gim(const Image &image)
{
    Bytes pixels;
    for (std::uint32_t y = 0; y < image.height; ++y)
    {
        for (std::uint32_t x = 0; x < image.Pitch(); ++x)
        {
            pixels.push_back(x < image.width * 4 ? image.Pixel(x / 4, y, x % 4) : 0xee);
        }
    }
    return GimOf(3, 32, image.width, image.height, image.alignment, pixels);
}

/** A fixture RCO: its images, each GIM as Gim made it unless a test changes it. */
struct Fixture
{
    std::vector<Image> images;
    std::vector<Bytes> gims;
    /** The image entries' format. */
    std::uint32_t format = 5;
    /** The image entries' compression. */
    std::uint32_t compression = 1;
    /** Added to the first entry's packed size. */
    std::uint32_t extra_packed = 0;
    /** Added to the first entry's unpacked size. */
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
