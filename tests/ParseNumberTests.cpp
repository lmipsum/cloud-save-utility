// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "text/ParseNumber.h"

#include <cstdint>
#include <optional>

TEST(NumberIsReadOnlyFromDigitsAlone)
{
    CHECK(ParseNumber<unsigned>("0") == 0u);
    CHECK(ParseNumber<unsigned long long>("18446744073709551615") == 18446744073709551615ULL);
    CHECK(ParseNumber<unsigned>("ff", 16) == 255u);
    CHECK(ParseNumber<unsigned>("FF", 16) == 255u);
    CHECK(ParseNumber<unsigned>("17", 8) == 15u);
    // Nothing, a sign, spaces, a prefix or anything after the digits is no number.
    CHECK(!ParseNumber<unsigned>(""));
    CHECK(!ParseNumber<unsigned>("-1"));
    CHECK(!ParseNumber<unsigned>("+1"));
    CHECK(!ParseNumber<unsigned>(" 1"));
    CHECK(!ParseNumber<unsigned>("1 "));
    CHECK(!ParseNumber<unsigned>("12a"));
    CHECK(!ParseNumber<unsigned>("0x1f", 16));
    CHECK(!ParseNumber<unsigned>("8", 8));
}

TEST(NumberTooLargeForItsTypeIsRefused)
{
    CHECK(!ParseNumber<unsigned long long>("18446744073709551616"));
    CHECK(!ParseNumber<std::uint32_t>("4294967296"));
    CHECK(ParseNumber<std::uint32_t>("4294967295") == 4294967295u);
    CHECK(!ParseNumber<unsigned char>("100", 16));
}
