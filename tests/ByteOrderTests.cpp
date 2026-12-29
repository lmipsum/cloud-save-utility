// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "binary/ByteOrder.h"

#include <cstdint>
#include <string>

TEST(NumbersAreKeptInTheirFilesByteOrderWhateverTheCpu)
{
    const std::string bytes("\x01\x02\x03\x04\x05\x06\x07\x08", 8);
    CHECK_EQUAL(std::uint16_t{0x0203}, ReadBigEndian<std::uint16_t>(bytes, 1));
    CHECK_EQUAL(std::uint64_t{0x0102030405060708}, ReadBigEndian<std::uint64_t>(bytes, 0));
    CHECK_EQUAL(std::uint16_t{0x0302}, ReadLittleEndian<std::uint16_t>(bytes, 1));
    CHECK_EQUAL(std::uint32_t{0x04030201}, ReadLittleEndian<std::uint32_t>(bytes, 0));

    std::string written(8, '\0');
    WriteBigEndian<std::uint64_t>(written, 0, 0x0102030405060708);
    CHECK_EQUAL(bytes, written);
    WriteLittleEndian<std::uint32_t>(written, 4, 0x01020304);
    CHECK_EQUAL(std::string("\x01\x02\x03\x04\x04\x03\x02\x01", 8), written);

    std::string appended("x");
    AppendBigEndian<std::uint32_t>(appended, 0x89ABCDEF);
    CHECK_EQUAL(std::string("x\x89\xAB\xCD\xEF"), appended);
}
