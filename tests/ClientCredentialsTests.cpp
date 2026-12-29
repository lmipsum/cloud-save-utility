// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "auth/ClientCredentials.h"

#include <string>

TEST(DeobfuscateUndoesTheScriptThatPublishesTheClient)
{
    // Written by scripts/obfuscate_client.py from these values; the id is longer than the key, so
    // the key's repeat is covered too.
    CHECK_EQUAL(
        std::string("client-id-0123456789-abcdefghijklmnopqrstuvwxyz-0123456789-abcdefghij"),
        Deobfuscate("010d5a075d17180c5c4b560256060c0506055c0e1c0454535d0055555f59585e595b5e5643"
                    "42114644104f4e4f4b1c4b04535657500700015b5a4c025453540404065b0b59"));
    CHECK_EQUAL(std::string("client-secret"), Deobfuscate("010d5a075d1718165d05145610"));
}

TEST(DeobfuscateRefusesTextThatIsNotHex)
{
    CHECK_EQUAL(std::string(), Deobfuscate("0x"));
    CHECK_EQUAL(std::string(), Deobfuscate("010"));
}

TEST(AClientIsCompleteOnlyWithAnIdAndASecret)
{
    CHECK((ClientCredentials{"id", "secret"}.IsComplete()));
    CHECK(!(ClientCredentials{"id", ""}.IsComplete()));
    CHECK(!(ClientCredentials{"", "secret"}.IsComplete()));
}
