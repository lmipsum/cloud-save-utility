// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

/** Bytes as lower-case hex digits, two to a byte, as an MD5 is written. */
std::string HexDigits(std::string_view bytes);

/** A 32-bit number as eight lower-case hex digits, as printf's "%08x" writes it. */
std::string HexWord(std::uint32_t word);

/** Whether a text holds lower-case hex digits alone; true for an empty one. */
bool IsLowerHex(std::string_view text);

/**
 * The bytes hex digits stand for, two digits to a byte.
 * @param hex the digits, in either case
 * @return nothing when the text has an odd length or anything but hex digits
 */
std::optional<std::string> HexBytes(std::string_view hex);
