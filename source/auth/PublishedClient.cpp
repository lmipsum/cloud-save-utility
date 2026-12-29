// SPDX-License-Identifier: GPL-3.0-or-later
#include "auth/PublishedClient.h"

#include "log/DebugLog.h"

PublishedClient::PublishedClient(LocalStorage &storage, const std::string &path,
                                 const std::string &provider, const Fetch &fetch)
    : m_storage(storage), m_path(path), m_provider(provider), m_fetch(fetch)
{
}

ClientCredentials PublishedClient::Get()
{
    std::string file;
    const ClientCredentials kept = m_storage.Read(m_path, file)
                                       ? ReadPublishedCredentials(file, m_provider)
                                       : ClientCredentials();
    return kept.IsComplete() ? kept : FetchAndKeep();
}

bool PublishedClient::Renew(ClientCredentials &client)
{
    if (m_renewTried)
    {
        return false;
    }
    m_renewTried = true;
    const ClientCredentials fetched = FetchAndKeep();
    if (!fetched.IsComplete() || (fetched.id == client.id && fetched.secret == client.secret))
    {
        debugPrintf("PublishedClient::Renew: no other client is published\n");
        return false;
    }
    client = fetched;
    return true;
}

ClientCredentials PublishedClient::FetchAndKeep()
{
    std::string file;
    const ClientCredentials fetched =
        m_fetch(file) ? ReadPublishedCredentials(file, m_provider) : ClientCredentials();
    // Without it kept, the next launch fetches it again, as before it was ever kept.
    if (fetched.IsComplete() && !m_storage.Write(m_path, file))
    {
        debugPrintf("PublishedClient: the client cannot be kept\n");
    }
    return fetched;
}
