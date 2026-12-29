// SPDX-License-Identifier: GPL-3.0-or-later
// Bytes as zlib and the RCO format lay them out, for the tests of the RCO reader's reading of them.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

using Bytes = std::vector<std::uint8_t>;

/** zlib's checksum of the bytes a stream inflates to. */
inline std::uint32_t Adler32(const Bytes &data)
{
    std::uint32_t low = 1;
    std::uint32_t high = 0;
    for (std::uint8_t byte : data)
    {
        low = (low + byte) % 65521;
        high = (high + low) % 65521;
    }
    return (high << 16) | low;
}

/** A big-endian word, as zlib's checksum and the RCO's words are. */
inline void PutWord(Bytes &bytes, std::uint32_t value)
{
    for (int shift = 24; shift >= 0; shift -= 8)
    {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

/** A little-endian halfword, as a stored block's lengths are. */
inline void PutLittleHalf(Bytes &bytes, std::uint32_t value)
{
    bytes.push_back(static_cast<std::uint8_t>(value));
    bytes.push_back(static_cast<std::uint8_t>(value >> 8));
}

/** A zlib stream of stored blocks, each as long as it may be. */
inline Bytes StoredZlib(const Bytes &data)
{
    Bytes stream = {0x78, 0x01};
    std::size_t at = 0;
    do
    {
        const std::size_t length = std::min<std::size_t>(data.size() - at, 0xffff);
        stream.push_back(at + length == data.size() ? 1 : 0);
        PutLittleHalf(stream, static_cast<std::uint32_t>(length));
        PutLittleHalf(stream, static_cast<std::uint32_t>(~length & 0xffff));
        stream.insert(stream.end(), data.begin() + static_cast<std::ptrdiff_t>(at),
                      data.begin() + static_cast<std::ptrdiff_t>(at + length));
        at += length;
    } while (at < data.size());
    PutWord(stream, Adler32(data));
    return stream;
}
