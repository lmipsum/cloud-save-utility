// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "SaveFiles.h"

#include "sync/ParamSfo.h"

#include <string>

TEST(SaveTextsAreReadFromParamSfo)
{
    const SaveTexts texts =
        ReadSfoTexts(MakeSfo(SaveTexts{"Game One", "Chapter 3", "Level 12\nPlayed: 10:00"},
                             TestOwner(1, 'a', "0123456789abcdef")));
    CHECK_EQUAL(std::string("Game One"), texts.title);
    CHECK_EQUAL(std::string("Chapter 3"), texts.subtitle);
    CHECK_EQUAL(std::string("Level 12\nPlayed: 10:00"), texts.detail);
    CHECK_EQUAL(std::string(), ReadSfoTexts(MakeSfo("Game One")).detail);
}

TEST(GameTitleIsReadFromParamSfo)
{
    const std::string sfo = MakeSfo("Game One");
    CHECK_EQUAL(std::string("Game One"), ReadSfoTitle(sfo));
    CHECK_EQUAL(std::string(), ReadSfoTitle(sfo.substr(0, sfo.size() - 4)));
    CHECK_EQUAL(std::string(), ReadSfoTitle("sfo-1"));
}

TEST(CopyProtectionIsReadFromTheSaveAttributes)
{
    const SaveOwner owner = TestOwner(1, 'a', "0123456789abcdef");
    CHECK(ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner, 1)));
    CHECK(ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner, 0x21)));
    CHECK(!ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner, 0x20)));
    // No attributes, or no PARAM.SFO at all.
    CHECK(!ReadSfoCopyProtected(MakeSfo(SaveTexts{"Game", "Sub", ""}, owner)));
    CHECK(!ReadSfoCopyProtected(std::string()));
    CHECK(!ReadSfoCopyProtected(std::string("not a PARAM.SFO at all, just some text")));
}
