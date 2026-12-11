// SPDX-License-Identifier: GPL-3.0-or-later
// The published Google client: kept in the game data once fetched, and fetched anew only when none
// is kept whole or Google no longer knows the kept one.
#include "Check.h"
#include "TestConsole.h"

#include "auth/ClientCredentials.h"
#include "auth/PublishedClient.h"

#include <cstdio>
#include <string>

namespace
{
const char kKept[] = "/dev_hdd0/game/CSUT00001DATA/USRDIR/published_client.json";

/** A value as scripts/obfuscate_client.py writes it: XORed with Deobfuscate()'s key, as hex. */
std::string Obfuscated(const std::string &text)
{
    // XOR undoes itself: the key is what zero bytes deobfuscate to.
    const std::string key = Deobfuscate(std::string(2 * text.size(), '0'));
    std::string hex;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        char digits[3];
        std::snprintf(digits, sizeof digits, "%02x", static_cast<unsigned char>(text[i] ^ key[i]));
        hex += digits;
    }
    return hex;
}

/** A published file with one Google client. */
std::string PublishedFile(const std::string &id, const std::string &secret)
{
    return "{\"google\": {\"client_id\": \"" + Obfuscated(id) + "\", \"client_secret\": \"" +
           Obfuscated(secret) + "\"}}";
}

/** The project's site as the tests see it: the file it serves, and how often it was asked. */
struct Site
{
    std::string file;
    bool reachable = true;
    int fetches = 0;

    PublishedClient::Fetch Fetch()
    {
        return [this](std::string &body)
        {
            ++fetches;
            body = file;
            return reachable;
        };
    }
};
} // namespace

TEST(ThePublishedClientIsFetchedOnceAndKeptForLaterLaunches)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/game/CSUT00001DATA/USRDIR");
    Site site;
    site.file = PublishedFile("id-1", "secret-1");
    PublishedClient first(console, kKept, "google", site.Fetch());
    const ClientCredentials client = first.Get();
    CHECK(client.id == "id-1" && client.secret == "secret-1");
    CHECK_EQUAL(1, site.fetches);
    // Kept as published, its values obfuscated.
    CHECK_EQUAL(site.file, console.Content(kKept));
    CHECK(console.Content(kKept).find("secret-1") == std::string::npos);
    // A later launch takes the kept one, even offline.
    site.reachable = false;
    PublishedClient later(console, kKept, "google", site.Fetch());
    CHECK(later.Get().secret == "secret-1");
    CHECK_EQUAL(1, site.fetches);
}

TEST(AKeptClientThatIsNotWholeIsFetchedAgain)
{
    TestConsole console;
    console.Put(kKept, "{\"google\": {\"client_id\": \"" + Obfuscated("id-1") + "\"}}", 1000);
    Site site;
    site.file = PublishedFile("id-2", "secret-2");
    PublishedClient published(console, kKept, "google", site.Fetch());
    CHECK(published.Get().id == "id-2");
    CHECK_EQUAL(site.file, console.Content(kKept));
    // Neither kept nor fetched: no client, and the broken file is not replaced by nothing.
    console.Put(kKept, "not json", 1000);
    site.reachable = false;
    CHECK(!published.Get().IsComplete());
    CHECK_EQUAL(std::string("not json"), console.Content(kKept));
}

TEST(AClientGoogleNoLongerKnowsIsRenewedFromThePublishedFile)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/game/CSUT00001DATA/USRDIR");
    Site site;
    site.file = PublishedFile("id-1", "secret-1");
    PublishedClient run(console, kKept, "google", site.Fetch());
    ClientCredentials client = run.Get();
    // The same client published still: nothing to send again with.
    CHECK(!run.Renew(client));
    site.file = PublishedFile("id-1", "secret-2");
    PublishedClient renewing(console, kKept, "google", site.Fetch());
    CHECK(renewing.Renew(client) && client.secret == "secret-2");
    CHECK_EQUAL(site.file, console.Content(kKept));
    site.reachable = false;
    PublishedClient offline(console, kKept, "google", site.Fetch());
    CHECK(!offline.Renew(client) && client.secret == "secret-2");
}

TEST(TheClientIsRenewedAtMostOnceARun)
{
    TestConsole console;
    console.MakeDirectories("/dev_hdd0/game/CSUT00001DATA/USRDIR");
    Site site;
    site.file = PublishedFile("id-1", "secret-1");
    PublishedClient published(console, kKept, "google", site.Fetch());
    ClientCredentials client = published.Get();
    const int fetches = site.fetches;
    // Every request Google refuses asks again; only the first fetches, whatever came of it.
    CHECK(!published.Renew(client));
    site.file = PublishedFile("id-2", "secret-2");
    CHECK(!published.Renew(client) && !published.Renew(client));
    CHECK_EQUAL(fetches + 1, site.fetches);
    CHECK(client.id == "id-1");
    // A renewal that worked is not fetched again either.
    PublishedClient next(console, kKept, "google", site.Fetch());
    CHECK(next.Renew(client) && client.id == "id-2");
    CHECK(!next.Renew(client));
    CHECK_EQUAL(fetches + 2, site.fetches);
}
