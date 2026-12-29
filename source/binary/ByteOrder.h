// SPDX-License-Identifier: GPL-3.0-or-later
// Numbers kept in files in a fixed byte order, read and written a byte at a time: that works
// alike on the console and on the PC that runs the tests, and needs no alignment.
#pragma once

#include <concepts>
#include <cstddef>
#include <string>

/** The big-endian number of sizeof(Number) bytes at an offset; the caller checks the bounds. */
template <std::unsigned_integral Number>
Number ReadBigEndian(const std::string &bytes, std::size_t offset)
{
    Number value = 0;
    for (std::size_t i = 0; i < sizeof(Number); ++i)
    {
        value = static_cast<Number>(value << 8) | static_cast<unsigned char>(bytes[offset + i]);
    }
    return value;
}

/** Writes a big-endian number at an offset; the caller checks the bounds. */
template <std::unsigned_integral Number>
void WriteBigEndian(std::string &bytes, std::size_t offset, Number value)
{
    for (std::size_t i = sizeof(Number); i > 0; --i)
    {
        bytes[offset + i - 1] = static_cast<char>(value & 0xff);
        value >>= 8;
    }
}

/** Adds a big-endian number at the end. */
template <std::unsigned_integral Number> void AppendBigEndian(std::string &bytes, Number value)
{
    bytes.append(sizeof(Number), '\0');
    WriteBigEndian(bytes, bytes.size() - sizeof(Number), value);
}

/** The little-endian number of sizeof(Number) bytes at an offset; the caller checks the bounds. */
template <std::unsigned_integral Number>
Number ReadLittleEndian(const std::string &bytes, std::size_t offset)
{
    Number value = 0;
    for (std::size_t i = sizeof(Number); i > 0; --i)
    {
        value = static_cast<Number>(value << 8) | static_cast<unsigned char>(bytes[offset + i - 1]);
    }
    return value;
}

/** Writes a little-endian number at an offset; the caller checks the bounds. */
template <std::unsigned_integral Number>
void WriteLittleEndian(std::string &bytes, std::size_t offset, Number value)
{
    for (std::size_t i = 0; i < sizeof(Number); ++i)
    {
        bytes[offset + i] = static_cast<char>(value & 0xff);
        value >>= 8;
    }
}
