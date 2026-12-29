// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "auth/ClientCredentials.h"
#include "sync/LocalStorage.h"

#include <functional>
#include <string>

/** Where the project publishes the app's clients (scripts/obfuscate_client.py writes it). */
const char publishedClientUrl[] = "https://lmipsum.github.io/cloud-save-utility/clients.json";

/**
 * The app's client as the project publishes it, kept in the game data once fetched, so that a
 * launch needs no request for it. It is fetched again only when none is kept whole, or when Google
 * no longer knows the kept one (Renew()), at most once a run. The file is kept as published, its
 * values obfuscated, and nothing of it is logged.
 */
class PublishedClient
{
  public:
    /** Fetches the published file; false when it cannot be fetched. */
    typedef std::function<bool(std::string &file)> Fetch;

    /**
     * @param storage the disk the file is kept on
     * @param path where the file is kept
     * @param provider whose client it is, as the file names it
     * @param fetch fetches the published file
     */
    PublishedClient(LocalStorage &storage, const std::string &path, const std::string &provider,
                    const Fetch &fetch);

    /** The kept client; fetched and kept when none is kept whole. Incomplete when neither works. */
    ClientCredentials Get();
    /**
     * Fetches the client anew, as Google no longer knows the one in use, and keeps it. Only the
     * run's first call fetches: the project publishes a new client seldom, so a later one in the
     * same run would only fetch the same file again for every request Google refuses.
     * @param client the client in use; receives the new one
     * @return false when it could not be fetched, is the one in use, or this run tried already
     */
    bool Renew(ClientCredentials &client);

  private:
    /**
     * Fetches the file and keeps it when it holds the client whole.
     * @return the client; incomplete when the file cannot be fetched or does not hold it whole
     */
    ClientCredentials FetchAndKeep();

    LocalStorage &m_storage;
    const std::string m_path;
    const std::string m_provider;
    const Fetch m_fetch;
    /** Whether Renew() has fetched in this run, whatever came of it. */
    bool m_renewTried = false;
};
