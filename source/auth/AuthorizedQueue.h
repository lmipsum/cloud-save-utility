// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "auth/AuthorizedSend.h"
#include "net/HttpClient.h"

#include <curl/curl.h>

#include <deque>
#include <functional>
#include <string>
#include <vector>

class GoogleDeviceAuth;

/** A request for AuthorizedQueue: everything but the bearer token. */
struct QueuedRequest
{
    /** "POST" or "PUT"; the body goes with either. */
    std::string method;
    std::string url;
    HttpClient::Headers headers;
    std::string body;
    Retry retry = Retry::AnyTransient;
};

/**
 * Sends many authorized requests at once, each on its own connection, by the rules of
 * SendAuthorized: a refreshed token after a 401, and doubling waits for a busy server. Between
 * turns it waits for its connections' sockets, or until a retry is due.
 * Everything, callbacks included, runs on the thread that calls Run(), so they need no locks.
 */
class AuthorizedQueue
{
  public:
    /** What a Prepare made of its request. */
    enum class Prepared
    {
        /** The request is built and goes out. */
        Send,
        /** Nothing goes out from the queue: whoever prepared it sees it through another way. */
        Elsewhere,
        /**
         * The request could not be built, as its content could not be made: its Done takes
         * HttpClient::kLocalError, so that it is not taken for one that went.
         */
        Refused
    };
    /** Builds the request when its turn comes. */
    typedef std::function<Prepared(QueuedRequest &request)> Prepare;
    /** Takes the result: the HTTP status, or below zero when no answer came, and the reply body. */
    typedef std::function<void(long status, const std::string &reply)> Done;
    /** Asked between requests; true lets the running ones finish and drops the rest. */
    typedef std::function<bool()> Stop;

    /**
     * @param auth the sign-in whose token every request carries
     * @param http whose settings, TLS sessions and DNS cache the requests share
     * @param parallel how many requests are sent at once at most
     */
    AuthorizedQueue(GoogleDeviceAuth &auth, const HttpClient &http, unsigned int parallel);
    ~AuthorizedQueue();

    /**
     * Queues a request; nothing is sent before Run(). A Done callback may queue more, which the
     * same Run() sends.
     * @param prepare builds the request when its turn comes
     * @param done takes the result, kLocalError when prepare refuses; not called when prepare
     *        sees it through elsewhere or Run() is stopped first
     */
    void Add(const Prepare &prepare, const Done &done);
    /** Sends the queued requests, at most parallel at a time, until all are done or stopped. */
    void Run(const Stop &stop);
    /** How many requests are being sent right now. */
    unsigned int Running() const;

  private:
    struct Item
    {
        Prepare prepare;
        Done done;
        QueuedRequest request;
        bool prepared = false;
        int attempt = 0;
        bool refreshed = false;
        unsigned long long notBefore = 0;
        unsigned long long wait = kFirstRetryWaitMicroseconds;
    };
    struct Slot
    {
        CURL *curl = NULL;
        curl_slist *headers = NULL;
        std::string reply;
        Item item;
        bool busy = false;
    };

    AuthorizedQueue(const AuthorizedQueue &) = delete;
    AuthorizedQueue &operator=(const AuthorizedQueue &) = delete;

    /** Fills idle slots with the queued items that may be sent now. */
    void StartReady();
    /** Sends item on slot, with a fresh token. */
    void Start(Slot &slot, Item &&item);
    /** Hands a finished request to its callback, or queues it again by the retry rules. */
    void Finish(Slot &slot, long status);
    /** Hands each request curl has finished to Finish(). */
    void FinishDone();
    /**
     * Waits until a connection's socket has something for curl, curl's own timeout is due, or the
     * next retry may be sent, whichever comes first.
     */
    void WaitForTurn();

    GoogleDeviceAuth &m_auth;
    const HttpClient &m_http;
    CURLM *m_multi;
    std::vector<Slot> m_slots;
    std::deque<Item> m_waiting;
};
