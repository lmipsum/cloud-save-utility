// SPDX-License-Identifier: GPL-3.0-or-later
// Stands in for curl's <curl/curl.h> when the app's code is built for the tests on a PC: the names
// of curl's easy, share and multi interfaces the app's network code uses, with the error codes'
// real values. The calls are the tests' own (FakeCurl.h): they answer from a script and send
// nothing, so the tests need no curl, not even on the big-endian build.
#pragma once

#include <cstddef>

typedef void CURL;
typedef void CURLSH;
typedef void CURLM;
typedef long long curl_off_t;

#define CURL_ERROR_SIZE 256

/** The easy interface's results; only these few the app tells apart. */
enum CURLcode
{
    CURLE_OK = 0,
    CURLE_COULDNT_RESOLVE_HOST = 6,
    CURLE_COULDNT_CONNECT = 7,
    CURLE_SSL_CONNECT_ERROR = 35,
    CURLE_GOT_NOTHING = 52
};

/** The easy handle's options the app sets. */
enum CURLoption
{
    CURLOPT_ACCEPT_ENCODING,
    CURLOPT_CAINFO,
    CURLOPT_CONNECTTIMEOUT,
    CURLOPT_CUSTOMREQUEST,
    CURLOPT_ERRORBUFFER,
    CURLOPT_FOLLOWLOCATION,
    CURLOPT_HEADERDATA,
    CURLOPT_HEADERFUNCTION,
    CURLOPT_HTTPHEADER,
    CURLOPT_INFILESIZE_LARGE,
    CURLOPT_LOW_SPEED_LIMIT,
    CURLOPT_LOW_SPEED_TIME,
    CURLOPT_NOPROGRESS,
    CURLOPT_NOSIGNAL,
    CURLOPT_POSTFIELDS,
    CURLOPT_POSTFIELDSIZE,
    CURLOPT_READDATA,
    CURLOPT_READFUNCTION,
    CURLOPT_SHARE,
    CURLOPT_SSL_VERIFYHOST,
    CURLOPT_SSL_VERIFYPEER,
    CURLOPT_UPLOAD,
    CURLOPT_URL,
    CURLOPT_USERAGENT,
    CURLOPT_WRITEDATA,
    CURLOPT_WRITEFUNCTION,
    CURLOPT_XFERINFOFUNCTION
};

enum CURLINFO
{
    CURLINFO_RESPONSE_CODE
};

enum CURLSHcode
{
    CURLSHE_OK
};

enum CURLSHoption
{
    CURLSHOPT_SHARE
};

enum curl_lock_data
{
    CURL_LOCK_DATA_DNS,
    CURL_LOCK_DATA_SSL_SESSION
};

enum CURLMcode
{
    CURLM_OK
};

enum CURLMoption
{
    CURLMOPT_MAX_HOST_CONNECTIONS
};

enum CURLMSG
{
    CURLMSG_NONE,
    CURLMSG_DONE
};

/** A message of the multi interface: a transfer that has finished, and how. */
struct CURLMsg
{
    CURLMSG msg;
    CURL *easy_handle;
    union
    {
        void *whatever;
        CURLcode result;
    } data;
};

struct curl_waitfd;

/** A list of strings, such as a request's headers. */
struct curl_slist
{
    char *data;
    curl_slist *next;
};

/** The write callback: takes count items of size bytes; returns the bytes it took. */
typedef size_t (*curl_write_callback)(char *data, size_t size, size_t count, void *userdata);

CURL *curl_easy_init();
CURLcode curl_easy_setopt(CURL *curl, CURLoption option, ...);
CURLcode curl_easy_perform(CURL *curl);
CURLcode curl_easy_getinfo(CURL *curl, CURLINFO info, ...);
void curl_easy_reset(CURL *curl);
void curl_easy_cleanup(CURL *curl);
const char *curl_easy_strerror(CURLcode result);
char *curl_easy_escape(CURL *curl, const char *text, int length);
void curl_free(void *pointer);

curl_slist *curl_slist_append(curl_slist *list, const char *text);
void curl_slist_free_all(curl_slist *list);

CURLSH *curl_share_init();
CURLSHcode curl_share_setopt(CURLSH *share, CURLSHoption option, ...);
CURLSHcode curl_share_cleanup(CURLSH *share);

CURLM *curl_multi_init();
CURLMcode curl_multi_setopt(CURLM *multi, CURLMoption option, ...);
CURLMcode curl_multi_add_handle(CURLM *multi, CURL *curl);
CURLMcode curl_multi_remove_handle(CURLM *multi, CURL *curl);
CURLMcode curl_multi_perform(CURLM *multi, int *running);
CURLMsg *curl_multi_info_read(CURLM *multi, int *left);
CURLMcode curl_multi_timeout(CURLM *multi, long *milliseconds);
CURLMcode curl_multi_wait(CURLM *multi, curl_waitfd *extra, unsigned int extraCount,
                          int timeoutMilliseconds, int *ready);
CURLMcode curl_multi_cleanup(CURLM *multi);
