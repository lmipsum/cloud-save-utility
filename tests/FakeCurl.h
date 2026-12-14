// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <curl/curl.h>

#include <deque>
#include <string>
#include <vector>

/**
 * curl as the tests' curl calls run it: every transfer, of the easy interface or the multi one,
 * takes the next answer in turn and notes what was sent. A multi transfer finishes at the next
 * curl_multi_perform(), in the order the handles were added.
 */
struct FakeCurl
{
    /** How a transfer ends: curl's result, and with CURLE_OK the server's status and body. */
    struct Answer
    {
        CURLcode result;
        long status;
        std::string body;
    };

    /** A request that went out. */
    struct Sent
    {
        /** "GET", "POST" or the custom method, such as "PUT". */
        std::string method;
        std::string url;
        std::vector<std::string> headers;
        std::string body;
        /** When it went out on the tests' clock (FakeClock.h), in microseconds. */
        unsigned long long at;
    };

    /** The answers the next transfers take, in turn; one past the last gets no answer. */
    std::deque<Answer> answers;
    /** Every request sent, in turn. */
    std::vector<Sent> sent;

    /** Starts anew: no answers, nothing sent. */
    void Reset();
    /** Queues an answer with the status and body. */
    void AddAnswer(long status, const std::string &body = std::string());
    /** Queues a transfer that fails with result, such as no connection. */
    void AddFailure(CURLcode result);
};

/** The curl of the tests' curl calls. */
extern FakeCurl fakeCurl;
