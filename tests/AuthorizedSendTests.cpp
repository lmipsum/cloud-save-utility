// SPDX-License-Identifier: GPL-3.0-or-later
// SendAuthorized's rules on the PC: which failures are sent again, the doubling waits between the
// attempts, and the one token refresh after a 401.
#include "Check.h"
#include "FakeClock.h"
#include "FakeCurl.h"
#include "FakeSignIn.h"
#include "RetryWaits.h"

#include "auth/AuthorizedSend.h"
#include "auth/GoogleDeviceAuth.h"

#include <deque>
#include <utility>

namespace
{
const char kRateLimited[] = R"({"error":{"code":403,"errors":[{"reason":"rateLimitExceeded"}]}})";
const char kUserRateLimited[] =
    R"({"error":{"code":403,"errors":[{"reason":"userRateLimitExceeded"}]}})";
const char kForbidden[] = R"({"error":{"code":403,"errors":[{"reason":"forbidden"}]}})";

/** A request that answers from a script, one answer an attempt, and notes each attempt's token. */
struct ScriptedRequest
{
    std::deque<std::pair<long, std::string>> answers;
    std::vector<std::string> tokens;

    /** The request SendAuthorized() sends; past the script, no answer comes. */
    Request Send()
    {
        return [this](const HttpClient::Headers &headers, std::string &reply)
        {
            tokens.push_back(BearerToken(headers));
            if (answers.empty())
            {
                reply.clear();
                return HttpClient::kNoAnswer;
            }
            const std::pair<long, std::string> answer = answers.front();
            answers.pop_front();
            reply = answer.second;
            return answer.first;
        };
    }
};

/** Starts a test anew: the clock, the sign-in and curl. */
void Fresh()
{
    fakeClock.Reset();
    fakeSignIn.Reset();
    fakeCurl.Reset();
}

/** Sends request signed in, with a token got before. */
long SendSignedIn(ScriptedRequest &request, Retry retry = Retry::AnyTransient)
{
    HttpClient http;
    GoogleDeviceAuth auth(http);
    auth.Refresh();
    fakeSignIn.refreshes = 0;
    std::string reply;
    return SendAuthorized(auth, HttpClient::Headers(), request.Send(), reply, retry);
}
} // namespace

TEST(SendAuthorizedSendsA429AgainAfterAWait)
{
    Fresh();
    ScriptedRequest request;
    request.answers = {{429, ""}, {200, "done"}};
    CHECK_EQUAL(200L, SendSignedIn(request));
    CHECK_EQUAL(size_t{2}, request.tokens.size());
    CHECK(RetryWaitsDouble(fakeClock.sleeps, 1));
}

TEST(SendAuthorizedSendsA403AgainOnlyForARateLimit)
{
    for (const char *reply : {kRateLimited, kUserRateLimited})
    {
        Fresh();
        ScriptedRequest request;
        request.answers = {{403, reply}, {200, ""}};
        CHECK_EQUAL(200L, SendSignedIn(request));
        CHECK(RetryWaitsDouble(fakeClock.sleeps, 1));
    }
    for (const char *reply : {kForbidden, "", "not json"})
    {
        Fresh();
        ScriptedRequest request;
        request.answers = {{403, reply}, {200, ""}};
        CHECK_EQUAL(403L, SendSignedIn(request));
        CHECK_EQUAL(size_t{1}, request.tokens.size());
        CHECK(fakeClock.sleeps.empty());
    }
}

TEST(SendAuthorizedRefreshesTheTokenOnceAfterA401)
{
    Fresh();
    ScriptedRequest request;
    request.answers = {{401, ""}, {200, ""}};
    CHECK_EQUAL(200L, SendSignedIn(request));
    CHECK_EQUAL(1, fakeSignIn.refreshes);
    // The repeat carries the new token, at once.
    CHECK(request.tokens == std::vector<std::string>({"token1", "token2"}));
    CHECK(fakeClock.sleeps.empty());

    // A second 401 is the answer: the new token is refused too.
    Fresh();
    request = ScriptedRequest();
    request.answers = {{401, ""}, {401, ""}, {200, ""}};
    CHECK_EQUAL(401L, SendSignedIn(request));
    CHECK_EQUAL(1, fakeSignIn.refreshes);
    CHECK_EQUAL(size_t{2}, request.tokens.size());

    // A refresh that fails ends the request: the old token would only be refused again.
    Fresh();
    request = ScriptedRequest();
    request.answers = {{401, ""}, {200, ""}};
    HttpClient http;
    GoogleDeviceAuth auth(http);
    auth.Refresh();
    fakeSignIn.refreshWorks = false;
    std::string reply;
    CHECK_EQUAL(401L, SendAuthorized(auth, HttpClient::Headers(), request.Send(), reply));
    CHECK_EQUAL(size_t{1}, request.tokens.size());
}

TEST(SendAuthorizedGetsATokenFirstWhenItHasNone)
{
    Fresh();
    ScriptedRequest request;
    request.answers = {{200, ""}};
    HttpClient http;
    GoogleDeviceAuth auth(http);
    std::string reply;
    CHECK_EQUAL(200L, SendAuthorized(auth, HttpClient::Headers(), request.Send(), reply));
    CHECK_EQUAL(1, fakeSignIn.refreshes);
    CHECK(request.tokens == std::vector<std::string>({"token1"}));
}

TEST(SendAuthorizedDoublesItsWaitAndGivesUpAfterItsAttempts)
{
    Fresh();
    ScriptedRequest request;
    for (int attempt = 0; attempt <= kSendAttempts; ++attempt)
    {
        request.answers.push_back({503, ""});
    }
    request.answers.push_back({200, "too late"});
    CHECK_EQUAL(503L, SendSignedIn(request));
    CHECK_EQUAL(size_t(kSendAttempts), request.tokens.size());
    // A wait before every repeat, none after the last attempt.
    CHECK(RetryWaitsDouble(fakeClock.sleeps, kSendAttempts - 1));
}

TEST(SendAuthorizedSendsAServerErrorAgainOnlyWhenTheRequestMayBeDoneTwice)
{
    for (const long status : {500L, 503L, HttpClient::kNoAnswer})
    {
        Fresh();
        ScriptedRequest request;
        request.answers = {{status, ""}, {200, ""}};
        CHECK_EQUAL(200L, SendSignedIn(request, Retry::AnyTransient));

        Fresh();
        request = ScriptedRequest();
        request.answers = {{status, ""}, {200, ""}};
        CHECK_EQUAL(status, SendSignedIn(request, Retry::OnlyRefused));
        CHECK_EQUAL(size_t{1}, request.tokens.size());
        CHECK(fakeClock.sleeps.empty());
    }
    // A request that never left, or a rate limit, was not done: sent again either way.
    for (const long status : {HttpClient::kNotSent, 429L})
    {
        Fresh();
        ScriptedRequest request;
        request.answers = {{status, ""}, {200, ""}};
        CHECK_EQUAL(200L, SendSignedIn(request, Retry::OnlyRefused));
        CHECK(RetryWaitsDouble(fakeClock.sleeps, 1));
    }
}

TEST(ReadErrorReasonReadsTheFirstReasonOfAGoogleError)
{
    CHECK_EQUAL(std::string("rateLimitExceeded"), ReadErrorReason(kRateLimited));
    CHECK_EQUAL(std::string(), ReadErrorReason(R"({"error":"invalid_grant"})"));
    CHECK_EQUAL(std::string(), ReadErrorReason("<html>"));
}
