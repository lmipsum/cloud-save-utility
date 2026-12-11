// SPDX-License-Identifier: GPL-3.0-or-later
#include "auth/ClientCredentials.h"

#include "json/Json.h"
#include "text/Hex.h"

#include <optional>

namespace
{
// scripts/obfuscate_client.py reads this line; keep it on one line.
const char kObfuscationKey[] = "ba3b3c5e8ff3d58002d71e609e327025560933c50e9972ff4bddd266ccac600a";

std::string KeepAsIs(const std::string &text)
{
    return text;
}
} // namespace

bool ClientCredentials::IsComplete() const
{
    return !id.empty() && !secret.empty();
}

ClientCredentials ReadCredentials(const Json &file, const std::string &provider,
                                  std::string (*decode)(const std::string &))
{
    const Json client = file[provider];
    ClientCredentials credentials;
    credentials.id = decode(client["client_id"].Str());
    credentials.secret = decode(client["client_secret"].Str());
    return credentials;
}

ClientCredentials LoadUserCredentials(const std::string &path, const std::string &provider)
{
    return ReadCredentials(Json::Load(path), provider, &KeepAsIs);
}

ClientCredentials ReadPublishedCredentials(const std::string &file, const std::string &provider)
{
    return ReadCredentials(Json::Parse(file), provider, &Deobfuscate);
}

std::string Deobfuscate(const std::string &hex)
{
    const std::optional<std::string> bytes = HexBytes(hex);
    if (!bytes)
    {
        return std::string();
    }
    const std::string key = kObfuscationKey;
    std::string text = *bytes;
    for (std::string::size_type i = 0; i < text.size(); ++i)
    {
        text[i] ^= key[i % key.size()];
    }
    return text;
}
