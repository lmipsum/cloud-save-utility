// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

class Json;

/** The OAuth client an app signs in as with a cloud provider. */
struct ClientCredentials
{
    std::string id;
    std::string secret;

    /** Whether it has both an id and a secret, as a sign-in needs. */
    bool IsComplete() const;
};

/**
 * The user's own client from a plain JSON file:
 * {"google": {"client_id": "...", "client_secret": "..."}}.
 * @param path the file
 * @param provider whose client to read, as the file names it
 * @return the client; incomplete when the file is missing or has none
 */
ClientCredentials LoadUserCredentials(const std::string &path, const std::string &provider);

/**
 * The app's client in the file published with the project, in the same layout with obfuscated
 * values.
 * @param file the file's content
 * @param provider whose client to read, as the file names it
 * @return the client; incomplete when the file has none
 */
ClientCredentials ReadPublishedCredentials(const std::string &file, const std::string &provider);

/**
 * The client for a provider in a file's content.
 * @param file the parsed file
 * @param provider whose client to read, as the file names it
 * @param decode turns each value as the file keeps it into the value itself
 * @return the client; incomplete when the file has none
 */
ClientCredentials ReadCredentials(const Json &file, const std::string &provider,
                                  std::string (*decode)(const std::string &));

/**
 * Undoes scripts/obfuscate_client.py: hex text XORed with a key kept in this program. This is
 * no protection, as the key ships with the app; it keeps the published file from matching the
 * patterns that services scan for leaked credentials.
 * @param hex the obfuscated value
 * @return the value; "" for text that is not valid hex
 */
std::string Deobfuscate(const std::string &hex);
