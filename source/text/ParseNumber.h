// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <charconv>
#include <concepts>
#include <optional>
#include <string_view>
#include <system_error>

/**
 * A whole text read as a number without a sign. from_chars, unlike strtoull, takes no spaces or
 * sign (strtoull reads "-1" as the largest number) and tells an overflow without errno.
 * @param text digits alone: no spaces, sign or prefix such as "0x"
 * @param base the digits' base; letters stand for the digits above 9 in either case
 * @return nothing when the text is empty, holds anything but digits or the number does not fit
 */
template <std::unsigned_integral Number>
std::optional<Number> ParseNumber(std::string_view text, int base = 10)
{
    Number number{};
    const char *const end = text.data() + text.size();
    const std::from_chars_result read = std::from_chars(text.data(), end, number, base);
    if (read.ec != std::errc() || read.ptr != end)
    {
        return std::nullopt;
    }
    return number;
}
