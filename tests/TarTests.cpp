// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "SaveFiles.h"

#include "sync/Tar.h"

#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

TEST(ArchiveIsTheSameWhateverTheOrderAndReadsBack)
{
    const std::vector<TarFile> files = {{"PARAM.SFO", "sfo"}, {"DATA.BIN", std::string(700, 'x')}};
    const std::string archive = MakeTar(files);
    CHECK_EQUAL(archive, MakeTar({files[1], files[0]}));
    std::vector<TarFile> read;
    CHECK(ReadTar(archive, read));
    CHECK_EQUAL(std::size_t(2), read.size());
    CHECK_EQUAL(std::string("DATA.BIN"), read[0].name);
    CHECK_EQUAL(std::string(700, 'x'), read[0].content);
    CHECK_EQUAL(std::string("sfo"), read[1].content);
}

TEST(ArchiveThatLeavesTheSaveOrIsCutShortIsRefused)
{
    std::vector<TarFile> read;
    CHECK(!ReadTar(MakeTar({{"..", "x"}}), read));
    CHECK(!ReadTar(MakeTar({{"DIR/FILE", "x"}}), read));
    const std::string archive = MakeTar({{"DATA.BIN", "data"}});
    CHECK(!ReadTar(archive.substr(0, archive.size() - 1024), read));
    std::string damaged = archive;
    damaged[0] = 'X';
    CHECK(!ReadTar(damaged, read));
}

namespace
{
/** A header for a file of 5 bytes, its size field replaced and its checksum made anew. */
std::string WithSizeField(const std::string &field)
{
    std::string header = TarHeader("DATA.BIN", 5);
    const std::size_t sizeOffset = 124;
    const std::size_t checksumOffset = 148;
    const std::size_t checksumLength = 8;
    header.replace(sizeOffset, field.size(), field);
    header.replace(checksumOffset, checksumLength, checksumLength, ' ');
    unsigned sum = 0;
    for (const char byte : header)
    {
        sum += static_cast<unsigned char>(byte);
    }
    char checksum[checksumLength];
    std::snprintf(checksum, sizeof checksum, "%06o", sum);
    header.replace(checksumOffset, 7, checksum, 7);
    return header;
}
} // namespace

TEST(HeaderNumberEndsAtANulOrASpace)
{
    std::string name;
    unsigned long long size = 0;
    CHECK(ReadTarHeader(TarHeader("DATA.BIN", 5), name, size) == TarBlock::File);
    CHECK_EQUAL(5ULL, size);
    CHECK(ReadTarHeader(WithSizeField(std::string("00000000007 ", 12)), name, size) ==
          TarBlock::File);
    CHECK_EQUAL(7ULL, size);
    // Twelve digits with no end take the whole field.
    CHECK(ReadTarHeader(WithSizeField("000000000011"), name, size) == TarBlock::File);
    CHECK_EQUAL(9ULL, size);
}

TEST(HeaderNumberThatIsEmptyOrNotOctalIsRefused)
{
    std::string name;
    unsigned long long size = 0;
    CHECK(ReadTarHeader(WithSizeField(std::string(12, '\0')), name, size) == TarBlock::Bad);
    CHECK(ReadTarHeader(WithSizeField(std::string(" 0000000005\0", 12)), name, size) ==
          TarBlock::Bad);
    CHECK(ReadTarHeader(WithSizeField(std::string("0000000008\0\0", 12)), name, size) ==
          TarBlock::Bad);
    CHECK(ReadTarHeader(WithSizeField(std::string("-0000000005\0", 12)), name, size) ==
          TarBlock::Bad);
}
