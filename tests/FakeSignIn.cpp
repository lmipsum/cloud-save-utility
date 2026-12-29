// SPDX-License-Identifier: GPL-3.0-or-later
// The tests' GoogleDeviceAuth: the calls of it that the app's request code makes, answered by
// fakeSignIn, so that the tests of that code need neither Google nor the sign-in's forms.
#include "FakeSignIn.h"

#include "auth/GoogleDeviceAuth.h"

FakeSignIn fakeSignIn;

void FakeSignIn::Reset()
{
    *this = FakeSignIn();
}

std::string BearerToken(const std::vector<std::string> &headers)
{
    static const std::string kPrefix = "Authorization: Bearer ";
    for (const std::string &header : headers)
    {
        if (header.compare(0, kPrefix.size(), kPrefix) == 0)
        {
            return header.substr(kPrefix.size());
        }
    }
    return std::string();
}

GoogleDeviceAuth::GoogleDeviceAuth(HttpClient &http)
    : m_http(http), m_pollIntervalSeconds(0), m_signInRefused(false)
{
}

bool GoogleDeviceAuth::Refresh()
{
    ++fakeSignIn.refreshes;
    if (fakeSignIn.refreshWorks)
    {
        m_accessToken = "token" + std::to_string(++fakeSignIn.tokensGiven);
    }
    return fakeSignIn.refreshWorks;
}

const std::string &GoogleDeviceAuth::AccessToken() const
{
    return m_accessToken;
}
