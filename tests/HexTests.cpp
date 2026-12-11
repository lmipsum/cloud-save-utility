// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "text/Hex.h"

#include <string>

TEST(BytesAreWrittenAsLowerCaseHex)
{
    CHECK_EQUAL(std::string("00ff7f80"), HexDigits(std::string("\x00\xff\x7f\x80", 4)));
    CHECK(HexDigits("").empty());
    CHECK_EQUAL(std::string("00001234"), HexWord(0x1234));
    CHECK_EQUAL(std::string("ffffffff"), HexWord(0xffffffffu));
}

TEST(HexIsReadBackInEitherCase)
{
    CHECK(HexBytes("00ff7F80") == std::string("\x00\xff\x7f\x80", 4));
    CHECK(HexBytes("") == std::string());
    // An odd length, or anything but digits, is no hex.
    CHECK(!HexBytes("abc"));
    CHECK(!HexBytes("0g"));
    CHECK(!HexBytes("-1"));
    CHECK(!HexBytes("+1"));
    CHECK(!HexBytes(" 1"));
}

TEST(OnlyLowerCaseDigitsAreLowerHex)
{
    CHECK(IsLowerHex("0123456789abcdef"));
    CHECK(IsLowerHex(""));
    CHECK(!IsLowerHex("ABCDEF"));
    CHECK(!IsLowerHex("g"));
}
