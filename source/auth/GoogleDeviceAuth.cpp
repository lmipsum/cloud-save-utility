// SPDX-License-Identifier: GPL-3.0-or-later
#include "auth/GoogleDeviceAuth.h"

#include "json/Json.h"
#include "log/DebugLog.h"
#include "net/HttpClient.h"

#include <cstdint>
#include <limits>

namespace
{
const char kCodeUrl[] = "https://oauth2.googleapis.com/device/code";
const char kTokenUrl[] = "https://oauth2.googleapis.com/token";
// Only the files the app creates itself.
const char kScope[] = "https://www.googleapis.com/auth/drive.file";
const char kFormHeader[] = "Content-Type: application/x-www-form-urlencoded";
// RFC 8628 3.2: the interval when the server names none; 3.5: what slow_down adds to it.
const unsigned int kDefaultPollIntervalSeconds = 5;
const unsigned int kSlowDownExtraSeconds = 5;
} // namespace

GoogleDeviceAuth::GoogleDeviceAuth(HttpClient &http)
    : m_http(http), m_pollIntervalSeconds(kDefaultPollIntervalSeconds), m_signInRefused(false)
{
}

void GoogleDeviceAuth::SetClient(const ClientCredentials &client, const RenewClient &renew)
{
    m_client = client;
    m_renew = renew;
}

Json GoogleDeviceAuth::PostForm(const char *url, const std::function<std::string()> &form,
                                long &status)
{
    std::string body;
    status = m_http.Post(url, form(), HttpClient::Headers(1, kFormHeader), body);
    Json reply = Json::Parse(body);
    // RFC 6749 5.2: a client Google no longer knows, as after its secret changed; Google names a
    // deleted one apart.
    const std::string error = reply["error"].Str();
    if ((error == "invalid_client" || error == "deleted_client") && m_renew && m_renew(m_client))
    {
        debugPrintf("GoogleDeviceAuth: the client was refused (%s); sent again with the renewed "
                    "one\n",
                    error.c_str());
        status = m_http.Post(url, form(), HttpClient::Headers(1, kFormHeader), body);
        reply = Json::Parse(body);
    }
    return reply;
}

std::string GoogleDeviceAuth::Start()
{
    long status = 0;
    const Json reply = PostForm(
        kCodeUrl, [this]
        { return "client_id=" + m_http.Escape(m_client.id) + "&scope=" + m_http.Escape(kScope); },
        status);
    if (!HttpClient::Succeeded(status) || !reply.Has("device_code"))
    {
        debugPrintf("Device code request failed: %ld %s\n", status, reply["error"].Str().c_str());
        return std::string();
    }
    m_deviceCode = reply["device_code"].Str();
    m_verificationUrl = reply["verification_url"].Str();
    const std::int64_t interval = reply["interval"].Int64();
    m_pollIntervalSeconds = interval > 0 && interval <= std::numeric_limits<unsigned int>::max()
                                ? static_cast<unsigned int>(interval)
                                : kDefaultPollIntervalSeconds;
    return reply["user_code"].Str();
}

const std::string &GoogleDeviceAuth::VerificationUrl() const
{
    return m_verificationUrl;
}

GoogleDeviceAuth::Status GoogleDeviceAuth::Poll()
{
    long status = 0;
    const Json reply = PostForm(
        kTokenUrl,
        [this]
        {
            return "client_id=" + m_http.Escape(m_client.id) +
                   "&client_secret=" + m_http.Escape(m_client.secret) +
                   "&device_code=" + m_http.Escape(m_deviceCode) +
                   "&grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code";
        },
        status);
    if (HttpClient::Succeeded(status) && reply.Has("access_token"))
    {
        m_accessToken = reply["access_token"].Str();
        m_refreshToken = reply["refresh_token"].Str();
        return Approved;
    }
    const std::string error = reply["error"].Str();
    // RFC 8628 3.5: these two only mean the user has not answered yet.
    if (error == "slow_down")
    {
        m_pollIntervalSeconds += kSlowDownExtraSeconds;
        return Pending;
    }
    if (error == "authorization_pending")
    {
        return Pending;
    }
    debugPrintf("Device sign-in failed: %ld %s\n", status, error.c_str());
    return Failed;
}

unsigned int GoogleDeviceAuth::PollIntervalSeconds() const
{
    return m_pollIntervalSeconds;
}

bool GoogleDeviceAuth::Refresh()
{
    long status = 0;
    const Json reply = PostForm(
        kTokenUrl,
        [this]
        {
            return "client_id=" + m_http.Escape(m_client.id) +
                   "&client_secret=" + m_http.Escape(m_client.secret) +
                   "&refresh_token=" + m_http.Escape(m_refreshToken) + "&grant_type=refresh_token";
        },
        status);
    // RFC 6749 5.2: a refresh token that was revoked or has expired.
    m_signInRefused = reply["error"].Str() == "invalid_grant";
    if (!HttpClient::Succeeded(status) || !reply.Has("access_token"))
    {
        debugPrintf("Token refresh failed: %ld %s\n", status, reply["error"].Str().c_str());
        return false;
    }
    m_accessToken = reply["access_token"].Str();
    return true;
}

const std::string &GoogleDeviceAuth::AccessToken() const
{
    return m_accessToken;
}

const std::string &GoogleDeviceAuth::RefreshToken() const
{
    return m_refreshToken;
}

bool GoogleDeviceAuth::SignInRefused() const
{
    return m_signInRefused;
}

void GoogleDeviceAuth::SetRefreshToken(const std::string &token)
{
    // An access token of another sign-in must not be sent with this one.
    m_accessToken.clear();
    m_signInRefused = false;
    m_refreshToken = token;
}
