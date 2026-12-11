// SPDX-License-Identifier: GPL-3.0-or-later
// AuthorizedQueue's rules on the PC, which are SendAuthorized's: which failures are sent again, the
// doubling waits between the attempts, and the one token refresh after a 401.
#include "Check.h"
#include "FakeClock.h"
#include "FakeCurl.h"
#include "FakeSignIn.h"
#include "RetryWaits.h"

#include "auth/AuthorizedQueue.h"
#include "auth/GoogleDeviceAuth.h"

namespace
{
const char kRateLimited[] = R"({"error":{"code":403,"errors":[{"reason":"rateLimitExceeded"}]}})";
const char kUserRateLimited[] =
    R"({"error":{"code":403,"errors":[{"reason":"userRateLimitExceeded"}]}})";
const char kForbidden[] = R"({"error":{"code":403,"errors":[{"reason":"forbidden"}]}})";

/** What came of a queued request. */
struct Result
{
    bool done = false;
    long status = 0;
    std::string reply;
};

/** Starts a test anew: the clock, the sign-in and curl. */
void Fresh()
{
    fakeClock.Reset();
    fakeSignIn.Reset();
    fakeCurl.Reset();
}

/**
 * Sends one request through a queue, signed in with a token got before, and runs the queue until
 * it is done.
 */
Result SendQueued(Retry retry = Retry::AnyTransient, bool refreshWorks = true)
{
    HttpClient http;
    GoogleDeviceAuth auth(http);
    auth.Refresh();
    fakeSignIn.refreshes = 0;
    fakeSignIn.refreshWorks = refreshWorks;
    AuthorizedQueue queue(auth, http, 1);
    Result result;
    queue.Add(
        [retry](QueuedRequest &request)
        {
            request.method = "PUT";
            request.url = "https://example.invalid/file";
            request.body = "content";
            request.retry = retry;
            return AuthorizedQueue::Prepared::Send;
        },
        [&result](long status, const std::string &reply)
        {
            result.done = true;
            result.status = status;
            result.reply = reply;
        });
    queue.Run([] { return false; });
    return result;
}

/** The waits between the requests sent, on the tests' clock. */
std::vector<unsigned long long> WaitsBetweenSends()
{
    std::vector<unsigned long long> waits;
    for (std::size_t i = 1; i < fakeCurl.sent.size(); ++i)
    {
        waits.push_back(fakeCurl.sent[i].at - fakeCurl.sent[i - 1].at);
    }
    return waits;
}
} // namespace

TEST(AuthorizedQueueSendsTheRequestWithTheToken)
{
    Fresh();
    fakeCurl.AddAnswer(200, "done");
    const Result result = SendQueued();
    CHECK(result.done);
    CHECK_EQUAL(200L, result.status);
    CHECK_EQUAL(std::string("done"), result.reply);
    CHECK_EQUAL(std::size_t{1}, fakeCurl.sent.size());
    CHECK_EQUAL(std::string("PUT"), fakeCurl.sent[0].method);
    CHECK_EQUAL(std::string("content"), fakeCurl.sent[0].body);
    CHECK_EQUAL(std::string("token1"), BearerToken(fakeCurl.sent[0].headers));
}

TEST(AuthorizedQueueSendsA429AgainAfterAWait)
{
    Fresh();
    fakeCurl.AddAnswer(429);
    fakeCurl.AddAnswer(200);
    CHECK_EQUAL(200L, SendQueued().status);
    CHECK(RetryWaitsDouble(WaitsBetweenSends(), 1));
}

TEST(AuthorizedQueueSendsA403AgainOnlyForARateLimit)
{
    for (const char *reply : {kRateLimited, kUserRateLimited})
    {
        Fresh();
        fakeCurl.AddAnswer(403, reply);
        fakeCurl.AddAnswer(200);
        CHECK_EQUAL(200L, SendQueued().status);
        CHECK(RetryWaitsDouble(WaitsBetweenSends(), 1));
    }
    for (const char *reply : {kForbidden, ""})
    {
        Fresh();
        fakeCurl.AddAnswer(403, reply);
        fakeCurl.AddAnswer(200);
        const Result result = SendQueued();
        CHECK_EQUAL(403L, result.status);
        CHECK_EQUAL(std::string(reply), result.reply);
        CHECK_EQUAL(std::size_t{1}, fakeCurl.sent.size());
    }
}

TEST(AuthorizedQueueRefreshesTheTokenOnceAfterA401)
{
    Fresh();
    fakeCurl.AddAnswer(401);
    fakeCurl.AddAnswer(200);
    CHECK_EQUAL(200L, SendQueued().status);
    CHECK_EQUAL(1, fakeSignIn.refreshes);
    // The repeat carries the new token, at once.
    CHECK_EQUAL(std::size_t{2}, fakeCurl.sent.size());
    CHECK_EQUAL(std::string("token2"), BearerToken(fakeCurl.sent[1].headers));
    CHECK(WaitsBetweenSends() == std::vector<unsigned long long>({0}));

    // A second 401 is the answer: the new token is refused too.
    Fresh();
    fakeCurl.AddAnswer(401);
    fakeCurl.AddAnswer(401);
    fakeCurl.AddAnswer(200);
    CHECK_EQUAL(401L, SendQueued().status);
    CHECK_EQUAL(1, fakeSignIn.refreshes);
    CHECK_EQUAL(std::size_t{2}, fakeCurl.sent.size());

    // A refresh that fails ends the request: the old token would only be refused again.
    Fresh();
    fakeCurl.AddAnswer(401);
    fakeCurl.AddAnswer(200);
    CHECK_EQUAL(401L, SendQueued(Retry::AnyTransient, false).status);
    CHECK_EQUAL(std::size_t{1}, fakeCurl.sent.size());
}

TEST(AuthorizedQueueDoublesItsWaitAndGivesUpAfterItsAttempts)
{
    Fresh();
    for (int attempt = 0; attempt <= kSendAttempts; ++attempt)
    {
        fakeCurl.AddAnswer(503);
    }
    fakeCurl.AddAnswer(200, "too late");
    CHECK_EQUAL(503L, SendQueued().status);
    CHECK_EQUAL(std::size_t(kSendAttempts), fakeCurl.sent.size());
    CHECK(RetryWaitsDouble(WaitsBetweenSends(), kSendAttempts - 1));
}

TEST(AuthorizedQueueSendsAServerErrorAgainOnlyWhenTheRequestMayBeDoneTwice)
{
    // A server error, or a request that got no answer: perhaps done already.
    for (const bool noAnswer : {false, true})
    {
        for (const Retry retry : {Retry::AnyTransient, Retry::OnlyRefused})
        {
            Fresh();
            if (noAnswer)
            {
                fakeCurl.AddFailure(CURLE_GOT_NOTHING);
            }
            else
            {
                fakeCurl.AddAnswer(500);
            }
            fakeCurl.AddAnswer(200);
            const long failed = noAnswer ? HttpClient::kNoAnswer : 500L;
            CHECK_EQUAL(retry == Retry::AnyTransient ? 200L : failed, SendQueued(retry).status);
        }
    }
    // A request that never left, or a rate limit, was not done: sent again either way.
    Fresh();
    fakeCurl.AddFailure(CURLE_COULDNT_CONNECT);
    fakeCurl.AddAnswer(429);
    fakeCurl.AddAnswer(200);
    CHECK_EQUAL(200L, SendQueued(Retry::OnlyRefused).status);
    CHECK(RetryWaitsDouble(WaitsBetweenSends(), 2));
}

TEST(AuthorizedQueueSendsNothingForARequestItsPrepareSeesThroughElsewhere)
{
    Fresh();
    HttpClient http;
    GoogleDeviceAuth auth(http);
    auth.Refresh();
    AuthorizedQueue queue(auth, http, 2);
    bool done = false;
    queue.Add([](QueuedRequest &) { return AuthorizedQueue::Prepared::Elsewhere; },
              [&done](long, const std::string &) { done = true; });
    queue.Run([] { return false; });
    CHECK(!done);
    CHECK(fakeCurl.sent.empty());
}

TEST(AuthorizedQueueTellsARefusedPrepareAsALocalError)
{
    Fresh();
    HttpClient http;
    GoogleDeviceAuth auth(http);
    auth.Refresh();
    AuthorizedQueue queue(auth, http, 2);
    Result refused;
    queue.Add([](QueuedRequest &) { return AuthorizedQueue::Prepared::Refused; },
              [&refused](long status, const std::string &reply)
              {
                  refused.done = true;
                  refused.status = status;
                  refused.reply = reply;
              });
    queue.Run([] { return false; });
    CHECK(refused.done);
    CHECK_EQUAL(HttpClient::kLocalError, refused.status);
    CHECK(refused.reply.empty());
    CHECK(fakeCurl.sent.empty());
}
