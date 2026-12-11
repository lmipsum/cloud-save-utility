// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "sync/GameName.h"

#include <string>

TEST(TextIsCutWhereACharacterStarts)
{
    CHECK_EQUAL(std::string("abc"), CutText("abc", 5));
    // "é" is two bytes; a cut in its middle leaves it out whole.
    CHECK_EQUAL(std::string("a"), CutText("a\xc3\xa9", 2));
    CHECK_EQUAL(std::string("a\xc3\xa9"), CutText("a\xc3\xa9", 3));
}

TEST(AGameIsLabelledByItsTitleAndID)
{
    CHECK_EQUAL(std::string("Heavenly Sword (BCES00078)"),
                GameLabel("BCES00078", "Heavenly Sword"));
}

TEST(AGameLabelLeavesOutControlCharactersAndOuterSpaces)
{
    CHECK_EQUAL(std::string("Heavenly Sword (BCES00078)"),
                GameLabel("BCES00078", "  Heavenly\n Sword\x7f\t "));
    // Bytes from 0x80 stay, UTF-8 or not.
    CHECK_EQUAL(std::string("Caf\xc3\xa9\xff (BCES00078)"),
                GameLabel("BCES00078", "Caf\xc3\xa9\xff"));
}

TEST(AGameWithoutATitleIsLabelledByItsID)
{
    CHECK_EQUAL(std::string("BCES00078"), GameLabel("BCES00078", ""));
    CHECK_EQUAL(std::string("BCES00078"), GameLabel("BCES00078", " \x01\x1f "));
}

TEST(ALongTitleIsCutWhereACharacterStartsWithoutASpaceAtItsEnd)
{
    // "é" takes bytes 127 and 128, so the cut at 127 leaves it out whole, and the space before it.
    const std::string title = std::string(125, 'a') + " \xc3\xa9" + "bc";
    CHECK_EQUAL(std::string(125, 'a') + " (BCES00078)", GameLabel("BCES00078", title));
    CHECK_EQUAL(std::string(127, 'a') + " (BCES00078)",
                GameLabel("BCES00078", std::string(130, 'a')));
}
