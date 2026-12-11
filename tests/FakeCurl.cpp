// SPDX-License-Identifier: GPL-3.0-or-later
#include "FakeCurl.h"

#include "FakeClock.h"

#include <algorithm>
#include <cstdarg>
#include <cstdlib>
#include <cstring>

FakeCurl fakeCurl;

void FakeCurl::Reset()
{
    *this = FakeCurl();
}

void FakeCurl::AddAnswer(long status, const std::string &body)
{
    answers.push_back(FakeCurl::Answer{CURLE_OK, status, body});
}

void FakeCurl::AddFailure(CURLcode result)
{
    answers.push_back(FakeCurl::Answer{result, 0, std::string()});
}

namespace
{
/** An easy handle: the options a transfer goes by, and its status. */
struct Easy
{
    std::string url;
    curl_slist *headers = NULL;
    const char *postFields = NULL;
    long postFieldsSize = -1;
    std::string customRequest;
    curl_write_callback write = NULL;
    void *writeData = NULL;
    long status = 0;
};

/** A multi handle: its transfers, and the messages of those that finished. */
struct Multi
{
    std::vector<Easy *> added;
    std::vector<Easy *> finished;
    std::deque<CURLMsg> messages;
    /** The message curl_multi_info_read() gave last, which stays valid until its next call. */
    CURLMsg read;
};

/** Runs a transfer: notes what it sends, and hands it the next answer. */
CURLcode Transfer(Easy &easy)
{
    FakeCurl::Sent sent;
    sent.method = !easy.customRequest.empty() ? easy.customRequest
                  : easy.postFields != NULL   ? "POST"
                                              : "GET";
    sent.url = easy.url;
    for (curl_slist *header = easy.headers; header != NULL; header = header->next)
    {
        sent.headers.push_back(header->data);
    }
    if (easy.postFields != NULL)
    {
        sent.body = easy.postFieldsSize < 0
                        ? std::string(easy.postFields)
                        : std::string(easy.postFields, static_cast<size_t>(easy.postFieldsSize));
    }
    sent.at = fakeClock.now;
    fakeCurl.sent.push_back(sent);

    if (fakeCurl.answers.empty())
    {
        return CURLE_GOT_NOTHING;
    }
    FakeCurl::Answer answer = fakeCurl.answers.front();
    fakeCurl.answers.pop_front();
    if (answer.result != CURLE_OK)
    {
        return answer.result;
    }
    easy.status = answer.status;
    if (easy.write != NULL && !answer.body.empty())
    {
        easy.write(&answer.body[0], 1, answer.body.size(), easy.writeData);
    }
    return CURLE_OK;
}
} // namespace

CURL *curl_easy_init()
{
    return new Easy;
}

CURLcode curl_easy_setopt(CURL *curl, CURLoption option, ...)
{
    Easy &easy = *static_cast<Easy *>(curl);
    va_list arguments;
    va_start(arguments, option);
    // Only the options that shape what is sent and where the answer goes are kept.
    switch (option)
    {
    case CURLOPT_URL:
        easy.url = va_arg(arguments, const char *);
        break;
    case CURLOPT_HTTPHEADER:
        easy.headers = va_arg(arguments, curl_slist *);
        break;
    case CURLOPT_POSTFIELDS:
        easy.postFields = va_arg(arguments, const char *);
        break;
    case CURLOPT_POSTFIELDSIZE:
        easy.postFieldsSize = va_arg(arguments, long);
        break;
    case CURLOPT_CUSTOMREQUEST:
        easy.customRequest = va_arg(arguments, const char *);
        break;
    case CURLOPT_WRITEFUNCTION:
        easy.write = va_arg(arguments, curl_write_callback);
        break;
    case CURLOPT_WRITEDATA:
        easy.writeData = va_arg(arguments, void *);
        break;
    default:
        break;
    }
    va_end(arguments);
    return CURLE_OK;
}

CURLcode curl_easy_perform(CURL *curl)
{
    return Transfer(*static_cast<Easy *>(curl));
}

CURLcode curl_easy_getinfo(CURL *curl, CURLINFO info, ...)
{
    va_list arguments;
    va_start(arguments, info);
    if (info == CURLINFO_RESPONSE_CODE)
    {
        *va_arg(arguments, long *) = static_cast<Easy *>(curl)->status;
    }
    va_end(arguments);
    return CURLE_OK;
}

void curl_easy_reset(CURL *curl)
{
    *static_cast<Easy *>(curl) = Easy();
}

void curl_easy_cleanup(CURL *curl)
{
    delete static_cast<Easy *>(curl);
}

const char *curl_easy_strerror(CURLcode)
{
    return "the tests' curl error";
}

char *curl_easy_escape(CURL *, const char *text, int length)
{
    char *copy = static_cast<char *>(std::malloc(static_cast<size_t>(length) + 1));
    std::memcpy(copy, text, static_cast<size_t>(length));
    copy[length] = '\0';
    return copy;
}

void curl_free(void *pointer)
{
    std::free(pointer);
}

curl_slist *curl_slist_append(curl_slist *list, const char *text)
{
    curl_slist *item = new curl_slist{strdup(text), NULL};
    if (list == NULL)
    {
        return item;
    }
    curl_slist *last = list;
    while (last->next != NULL)
    {
        last = last->next;
    }
    last->next = item;
    return list;
}

void curl_slist_free_all(curl_slist *list)
{
    while (list != NULL)
    {
        curl_slist *next = list->next;
        std::free(list->data);
        delete list;
        list = next;
    }
}

CURLSH *curl_share_init()
{
    // Nothing is shared between the tests' transfers; the handle only has to be other than null.
    static int share;
    return &share;
}

CURLSHcode curl_share_setopt(CURLSH *, CURLSHoption, ...)
{
    return CURLSHE_OK;
}

CURLSHcode curl_share_cleanup(CURLSH *)
{
    return CURLSHE_OK;
}

CURLM *curl_multi_init()
{
    return new Multi;
}

CURLMcode curl_multi_setopt(CURLM *, CURLMoption, ...)
{
    return CURLM_OK;
}

CURLMcode curl_multi_add_handle(CURLM *multi, CURL *curl)
{
    static_cast<Multi *>(multi)->added.push_back(static_cast<Easy *>(curl));
    return CURLM_OK;
}

CURLMcode curl_multi_remove_handle(CURLM *multi, CURL *curl)
{
    Multi &handles = *static_cast<Multi *>(multi);
    for (std::vector<Easy *> *list : {&handles.added, &handles.finished})
    {
        list->erase(std::remove(list->begin(), list->end(), static_cast<Easy *>(curl)),
                    list->end());
    }
    return CURLM_OK;
}

CURLMcode curl_multi_perform(CURLM *multi, int *running)
{
    Multi &handles = *static_cast<Multi *>(multi);
    for (Easy *easy : handles.added)
    {
        if (std::find(handles.finished.begin(), handles.finished.end(), easy) ==
            handles.finished.end())
        {
            CURLMsg message;
            message.msg = CURLMSG_DONE;
            message.easy_handle = easy;
            message.data.result = Transfer(*easy);
            handles.messages.push_back(message);
            handles.finished.push_back(easy);
        }
    }
    *running = 0;
    return CURLM_OK;
}

CURLMsg *curl_multi_info_read(CURLM *multi, int *left)
{
    Multi &handles = *static_cast<Multi *>(multi);
    if (handles.messages.empty())
    {
        *left = 0;
        return NULL;
    }
    handles.read = handles.messages.front();
    handles.messages.pop_front();
    *left = static_cast<int>(handles.messages.size());
    return &handles.read;
}

CURLMcode curl_multi_timeout(CURLM *, long *milliseconds)
{
    // No timeout of curl's own: the transfers finish at the next curl_multi_perform().
    *milliseconds = -1;
    return CURLM_OK;
}

CURLMcode curl_multi_wait(CURLM *, curl_waitfd *, unsigned int, int timeoutMilliseconds, int *ready)
{
    // No socket wakes the wait: it lasts its whole timeout on the tests' clock.
    fakeClock.now += static_cast<unsigned long long>(timeoutMilliseconds) * 1000;
    *ready = 0;
    return CURLM_OK;
}

CURLMcode curl_multi_cleanup(CURLM *multi)
{
    delete static_cast<Multi *>(multi);
    return CURLM_OK;
}
