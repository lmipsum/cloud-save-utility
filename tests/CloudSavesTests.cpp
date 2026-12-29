// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "sync/CloudSaves.h"
#include "sync/ParamSfo.h"

#include <string>

TEST(DescriptionKeepsTheTextsLineByLine)
{
    const SaveTexts texts{"Game\nOne", "Chapter\n3", "Level 12\nPlayed: 10:00"};
    const std::string description = DescribeSave(texts);
    CHECK_EQUAL(std::string("Game One\nChapter 3\nLevel 12\nPlayed: 10:00"), description);
    const SaveTexts read = ReadDescription(description);
    CHECK_EQUAL(std::string("Game One"), read.title);
    CHECK_EQUAL(std::string("Chapter 3"), read.subtitle);
    CHECK_EQUAL(texts.detail, read.detail);
    // Empty texts keep their lines, which tells the description from an older one.
    CHECK_EQUAL(std::string("Game One\n\n"), DescribeSave(SaveTexts{"Game One", "", ""}));
    CHECK_EQUAL(std::string("Sub"),
                ReadDescription(DescribeSave(SaveTexts{"", "Sub", ""})).subtitle);
    CHECK_EQUAL(std::string("Ends\n"),
                ReadDescription(DescribeSave(SaveTexts{"T", "", "Ends\n"})).detail);
    CHECK_EQUAL(std::string("Game One"),
                ReadDescription(DescribeSave(SaveTexts{"Game\rOne", "", ""})).title);
    // An older description is the title alone, which may run over two lines.
    CHECK_EQUAL(std::string("Game One"), ReadDescription("Game One").title);
    const SaveTexts older = ReadDescription("Game\nOne");
    CHECK_EQUAL(std::string("Game One"), older.title);
    CHECK_EQUAL(std::string(), older.subtitle);
}
