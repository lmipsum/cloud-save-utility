// SPDX-License-Identifier: GPL-3.0-or-later
#include "text/Hex.h"

#include "binary/ByteOrder.h"
#include "text/ParseNumber.h"

namespace
{
const std::string_view kLowerDigits = "0123456789abcdef";
const std::size_t kDigitsPerByte = 2;
const int kHexBase = 16;
} // namespace

std::string HexDigits(std::string_view bytes)
{
    std::string hex;
    hex.reserve(bytes.size() * kDigitsPerByte);
    for (const char byte : bytes)
    {
        const unsigned char value = static_cast<unsigned char>(byte);
        hex += kLowerDigits[value >> 4];
        hex += kLowerDigits[value & 0xf];
    }
    return hex;
}

std::string HexWord(std::uint32_t word)
{
    std::string bytes;
    AppendBigEndian(bytes, word);
    return HexDigits(bytes);
}

bool IsLowerHex(std::string_view text)
{
    return text.find_first_not_of(kLowerDigits) == std::string_view::npos;
}

std::optional<std::string> HexBytes(std::string_view hex)
{
    if (hex.size() % kDigitsPerByte != 0)
    {
        return std::nullopt;
    }
    std::string bytes;
    bytes.reserve(hex.size() / kDigitsPerByte);
    for (std::size_t at = 0; at < hex.size(); at += kDigitsPerByte)
    {
        const std::optional<unsigned char> byte =
            ParseNumber<unsigned char>(hex.substr(at, kDigitsPerByte), kHexBase);
        if (!byte)
        {
            return std::nullopt;
        }
        bytes += static_cast<char>(*byte);
    }
    return bytes;
}
