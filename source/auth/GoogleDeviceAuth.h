// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "auth/ClientCredentials.h"
#include "json/Json.h"

#include <functional>
#include <string>

class HttpClient;

/**
 * OAuth 2.0 sign-in for devices without a browser (RFC 8628) against Google: the console
 * shows a code, the user approves it on another device, and the app keeps the refresh token.
 */
class GoogleDeviceAuth
{
  public:
    /** What came of a Poll(). */
    enum Status
    {
        /** The user approved the code; the tokens are kept. */
        Approved,
        /** The user has not answered yet; poll again after PollIntervalSeconds(). */
        Pending,
        /** The code was refused or has expired, or the request failed: only Start() goes on. */
        Failed
    };

    /**
     * Gives the client anew when Google no longer knows the one in use.
     * @param client the client in use; receives the new one
     * @return false when there is no other
     */
    typedef std::function<bool(ClientCredentials &client)> RenewClient;

    /** @param http the connection the sign-in's requests go over */
    explicit GoogleDeviceAuth(HttpClient &http);

    /**
     * The client to sign in as; needed before any other call.
     * @param client the client
     * @param renew asked once a request when Google answers that it does not know the client, and
     *        the request is then sent again with the new one; empty to keep the client as it is
     */
    void SetClient(const ClientCredentials &client, const RenewClient &renew = RenewClient());

    /** Asks for a new code; the code to show the user, or "" when the request failed. */
    std::string Start();
    /** The page where the user enters the code from Start(). */
    const std::string &VerificationUrl() const;
    /** Asks whether the user has approved the code yet; on approval the tokens are kept. */
    Status Poll();
    /** How long to wait before the next Poll(), as the server asks (RFC 8628 3.5). */
    unsigned int PollIntervalSeconds() const;
    /** Gets a new access token with the refresh token; false when it is no longer valid. */
    bool Refresh();
    /** Whether Google said at the last refresh that the refresh token is no longer valid. */
    bool SignInRefused() const;

    /** The token every request carries; empty until an approved Poll() or a Refresh() gave one. */
    const std::string &AccessToken() const;
    /** The token that gets new access tokens; empty when nobody is signed in. */
    const std::string &RefreshToken() const;
    /**
     * Takes a kept sign-in, or signs out. The access token and SignInRefused() are reset, so that
     * nothing of an earlier sign-in is sent with this one: the first request gets a new token.
     * @param token the refresh token; empty to sign out
     */
    void SetRefreshToken(const std::string &token);

  private:
    /**
     * Posts a form to one of Google's sign-in addresses; a form refused for a client Google does
     * not know is sent once more, built for the renewed client.
     * @param url the address
     * @param form builds the form for the client in use
     * @param status receives the HTTP status, or below zero when no answer came
     * @return the reply
     */
    Json PostForm(const char *url, const std::function<std::string()> &form, long &status);

    HttpClient &m_http;
    ClientCredentials m_client;
    RenewClient m_renew;
    std::string m_deviceCode;
    std::string m_verificationUrl;
    unsigned int m_pollIntervalSeconds;
    std::string m_accessToken;
    std::string m_refreshToken;
    bool m_signInRefused;
};
