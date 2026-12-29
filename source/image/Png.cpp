// SPDX-License-Identifier: GPL-3.0-or-later
#include "image/Png.h"

#include "binary/ByteOrder.h"

#include <cstdint>

#include <zlib.h>

namespace
{
const char kSignature[] = "\x89PNG\r\n\x1a\n";
const unsigned char kBitDepth = 8;
const unsigned char kColourRgba = 6;
const unsigned char kNoFilter = 0;

/** The CRC-32 a PNG chunk ends with, of its type and data: zlib's, the same as the standard's. */
std::uint32_t Crc32(const std::string &bytes)
{
    // A chunk is shorter than 2^31 bytes, which zlib's 32-bit length holds.
    return static_cast<std::uint32_t>(crc32(crc32(0L, Z_NULL, 0),
                                            reinterpret_cast<const Bytef *>(bytes.data()),
                                            static_cast<uInt>(bytes.size())));
}

/** Adds a chunk: the data's length, the type, the data and their CRC. */
void PutChunk(std::string &png, const std::string &type, const std::string &data)
{
    AppendBigEndian(png, static_cast<std::uint32_t>(data.size()));
    const std::string typed = type + data;
    png += typed;
    AppendBigEndian(png, Crc32(typed));
}
} // namespace

std::string EncodePng(const Picture &picture, const Compress &compress)
{
    std::string header;
    AppendBigEndian<std::uint32_t>(header, picture.width);
    AppendBigEndian<std::uint32_t>(header, picture.height);
    // Bit depth and colour type; compression and filter method 0, the standard's only ones, and
    // interlace method 0, none.
    header += static_cast<char>(kBitDepth);
    header += static_cast<char>(kColourRgba);
    header.append(3, '\0');
    const std::size_t row = std::size_t{picture.width} * 4;
    std::string rows;
    rows.reserve((row + 1) * picture.height);
    for (unsigned y = 0; y < picture.height; ++y)
    {
        rows += static_cast<char>(kNoFilter);
        rows.append(reinterpret_cast<const char *>(picture.rgba.data()) + y * row, row);
    }
    const std::string stream = compress(rows);
    if (stream.empty())
    {
        return std::string();
    }
    std::string png(kSignature, sizeof kSignature - 1);
    PutChunk(png, "IHDR", header);
    PutChunk(png, "IDAT", stream);
    PutChunk(png, "IEND", "");
    return png;
}
