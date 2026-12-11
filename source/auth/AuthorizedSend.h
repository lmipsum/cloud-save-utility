// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "net/HttpClient.h"

#include <functional>
#include <string>

class GoogleDeviceAuth;

/**
 * One HTTP request, sent with the headers it is given; writes the response body to reply and
 * returns the status, or below zero when no answer came.
 */
typedef std::function<long(const HttpClient::Headers &headers, std::string &reply)> Request;

/** Which failures a request is sent again after. */
enum class Retry
{
    /** No answer, a rate limit or a server error: for requests that may be done twice. */
    AnyTransient,
    /** Only a rate limit, or a request that never left, as neither was done: for creates. */
    OnlyRefused
};

/** How often a request is sent at most. */
const int kSendAttempts = 5;
/** The wait before the first repeat of a request, which doubles for each repeat after it. */
const unsigned long long kFirstRetryWaitMicroseconds = 1000000;
/** The most a retry waits beyond its doubling wait, picked at random. */
const unsigned long long kMaxRetryJitterMicroseconds = 1000000;

/**
 * Adds a random part to a retry wait, so that requests that failed together, such as on a rate
 * limit, are not sent again together.
 * @param wait the doubling wait
 * @return the wait plus less than kMaxRetryJitterMicroseconds
 */
unsigned long long AddJitter(unsigned long long wait);

/**
 * The first reason in a Google API error reply.
 * @param reply the response body
 * @return the reason, such as "rateLimitExceeded"; "" when the reply is not such an error
 */
std::string ReadErrorReason(const std::string &reply);

/**
 * Whether a failed request may pass on a later attempt.
 * @param status the HTTP status, or below zero when no answer came
 * @param reply the response body
 * @param retry which failures the request may be sent again after
 * @return true when it is worth sending the request again
 */
bool IsRetryable(long status, const std::string &reply, Retry retry);

/** The headers with an Authorization header for token added. */
HttpClient::Headers AddToken(const HttpClient::Headers &headers, const std::string &token);

/**
 * Sends a request with the sign-in's bearer token, built anew for every attempt. Without a token,
 * one is got first; an expired token is refreshed and the request sent again once; the failures
 * retry names get a few more attempts with a doubling wait.
 * @param auth the sign-in whose token the request carries
 * @param headers the request's headers, without the token
 * @param request sends one attempt
 * @param reply receives the response body of the last attempt
 * @param retry which failures the request is sent again after
 * @return the status of the last attempt, or below zero when no answer came
 */
long SendAuthorized(GoogleDeviceAuth &auth, const HttpClient::Headers &headers,
                    const Request &request, std::string &reply, Retry retry = Retry::AnyTransient);
