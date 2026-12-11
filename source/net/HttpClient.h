// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <curl/curl.h>

#include <string>
#include <vector>

/**
 * HTTPS requests over one reused curl handle, so later requests to the same host skip the TLS
 * handshake. Server certificates are checked against the CA bundle shipped with the app. The
 * handles of other parts that ApplyDefaults() sets up share its TLS sessions and DNS cache, so
 * that their new connections resume a session rather than make a full handshake. Only the app
 * thread sends requests, so the share needs no locks.
 *
 * Every request returns the HTTP status, or kNoAnswer, kNotSent or kLocalError when no response
 * arrived.
 */
class HttpClient
{
  public:
    typedef std::vector<std::string> Headers;
    /** The status of a request that got no answer; the server may have done it. */
    static constexpr long kNoAnswer = -1;
    /** The status of a request that never left: its host could not be resolved or reached. */
    static constexpr long kNotSent = -2;
    /** The status of a request that was not sent because a local file could not be opened. */
    static constexpr long kLocalError = -3;
    /** curl's progress callback: totals and bytes done so far, down and up. */
    typedef int (*Progress)(void *data, curl_off_t downTotal, curl_off_t downNow,
                            curl_off_t upTotal, curl_off_t upNow);

    HttpClient();
    ~HttpClient();

    /**
     * Sends a GET request.
     * @param url the address
     * @param headers the request's headers
     * @param body receives the response body; cleared first
     * @return the HTTP status, or kNoAnswer or kNotSent when no response arrived
     */
    long Get(const std::string &url, const Headers &headers, std::string &body);
    /**
     * Sends a POST request.
     * @param url the address
     * @param data the request body
     * @param headers the request's headers
     * @param body receives the response body; cleared first
     * @return the HTTP status, or kNoAnswer or kNotSent when no response arrived
     */
    long Post(const std::string &url, const std::string &data, const Headers &headers,
              std::string &body);
    /**
     * Sends a PUT request.
     * @param url the address
     * @param data the request body
     * @param headers the request's headers
     * @param body receives the response body; cleared first
     * @return the HTTP status, or kNoAnswer or kNotSent when no response arrived
     */
    long Put(const std::string &url, const std::string &data, const Headers &headers,
             std::string &body);
    /**
     * Saves the response body to a local file; follows redirects. A failed download leaves no
     * file.
     * @param url the address
     * @param headers the request's headers
     * @param path the local file, written over
     * @param progress reports the bytes moved so far; null for no reports
     * @return the HTTP status; kNoAnswer or kNotSent when no response arrived, kLocalError when
     *         the file cannot be written
     */
    long Download(const std::string &url, const Headers &headers, const std::string &path,
                  Progress progress);
    /**
     * Sends a local file as the body of a PUT, read as it goes.
     * @param url the address
     * @param headers the request's headers
     * @param path the local file
     * @param progress reports the bytes moved so far; null for no reports
     * @param body receives the response body; cleared first, untouched on kLocalError
     * @return the HTTP status; kNoAnswer or kNotSent when no response arrived, kLocalError when
     *         the file cannot be read
     */
    long Upload(const std::string &url, const Headers &headers, const std::string &path,
                Progress progress, std::string &body);

    /** The Location header of the last response; "" when it had none. */
    std::string Location() const;
    /** text with URL-unsafe characters percent-encoded. */
    std::string Escape(const std::string &text);

    /** True for a 2xx status. */
    static bool Succeeded(long status);
    /**
     * The status of a request that curl could not complete.
     * @param result curl's error
     * @return kNotSent when the request never left, kNoAnswer otherwise
     */
    static long FailedStatus(CURLcode result);
    /**
     * Gives a fresh curl handle the settings every request shares: the URL, the user agent,
     * certificate checks against the shipped CA bundle, the timeouts, and this client's TLS
     * sessions and DNS cache.
     * @param curl the handle
     * @param url the request's address
     */
    void ApplyDefaults(CURL *curl, const std::string &url) const;
    /** curl write callback that appends the received data to the std::string at body. */
    static size_t AppendToString(char *data, size_t size, size_t count, void *body);

  private:
    HttpClient(const HttpClient &);
    HttpClient &operator=(const HttpClient &);

    /** Resets the handle to the settings every request shares. */
    void Prepare(const std::string &url);
    /** Runs the prepared request with headers; the status, or FailedStatus(). */
    long Perform(const Headers &headers);

    /** curl header callback that keeps the Location header for Location(). */
    static size_t KeepHeader(char *data, size_t size, size_t count, void *client);

    /**
     * The TLS sessions and DNS answers every handle shares. Connections are not shared: curl
     * 7.64.1 has known faults with a connection cache shared by a multi handle.
     */
    CURLSH *m_share;
    CURL *m_curl;
    std::string m_location;
};
