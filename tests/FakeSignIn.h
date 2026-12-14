// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

/**
 * The sign-in as the tests' GoogleDeviceAuth runs it: AccessToken() and Refresh() only, without
 * Google. Each refresh that works gives a new token, "token1", "token2" and so on.
 */
struct FakeSignIn
{
    /** Whether a refresh gets a token. */
    bool refreshWorks = true;
    /** How many refreshes were asked for. */
    int refreshes = 0;
    /** How many tokens the refreshes gave. */
    int tokensGiven = 0;

    /** Starts anew: refreshes work, none was asked for, no token given. */
    void Reset();
};

/** The sign-in of the tests' GoogleDeviceAuth. */
extern FakeSignIn fakeSignIn;

/** The bearer token in a request's headers; "" when it carried none. */
std::string BearerToken(const std::vector<std::string> &headers);
