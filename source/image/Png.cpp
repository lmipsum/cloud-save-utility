// SPDX-License-Identifier: GPL-3.0-or-later
#include "image/Png.h"

#include <cstdint>

namespace
{
const char kSignature[] = "\x89PNG\r\n\x1a\n";
const unsigned char kBitDepth = 8;
const unsigned char kColourRgba = 6;
const unsigned char kNoFilter = 0;
const std::uint32_t kCrcPolynomial = 0xedb88320u;

void PutWord(std::string &bytes, std::uint32_t word)
{
    for (int shift = 24; shift >= 0; shift -= 8)
    {
        bytes += static_cast<char>((word >> shift) & 0xff);
    }
}

/** The CRC-32 a PNG chunk ends with, of its type and data. */
std::uint32_t Crc32(const std::string &bytes)
{
    std::uint32_t crc = 0xffffffffu;
    for (char byte : bytes)
    {
        crc ^= static_cast<unsigned char>(byte);
        for (int bit = 0; bit < 8; ++bit)
        {
            crc = (crc >> 1) ^ (kCrcPolynomial & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

void PutChunk(std::string &png, const std::string &type, const std::string &data)
{
    PutWord(png, static_cast<std::uint32_t>(data.size()));
    const std::string typed = type + data;
    png += typed;
    PutWord(png, Crc32(typed));
}
} // namespace

std::string EncodePng(const Picture &picture, const Compress &compress)
{
    std::string header;
    PutWord(header, picture.width);
    PutWord(header, picture.height);
    // Bit depth, colour type; compression, filter and interlace methods, all the standard's only.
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
