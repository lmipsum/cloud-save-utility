// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive/GoogleDrive.h"

#include "auth/AuthorizedSend.h"
#include "auth/GoogleDeviceAuth.h"
#include "console/ReadWholeFile.h"
#include "drive/TrashAnswer.h"
#include "log/DebugLog.h"
#include "text/ParseNumber.h"

#include <cstddef>
#include <cstdio>
#include <memory>
#include <optional>
#include <sstream>

#include <sys/file.h>

namespace
{
const char kFilesUrl[] = "https://www.googleapis.com/drive/v2/files";
// The storage Google counts against the account: all its services' use, and the limit.
const char kAboutUrl[] = "https://www.googleapis.com/drive/v2/about";
// The storage's use, and who the account is.
const char kAccountFields[] =
    "quotaBytesUsedAggregate,quotaBytesTotal,user(displayName,emailAddress)";
const char kUploadUrl[] = "https://www.googleapis.com/upload/drive/v2/files";
const char kFoundItemFields[] =
    "items(fileSize,id,md5Checksum,mimeType,modifiedDate,parents/id,title)";
// What Drive answers about a file it has just stored.
const char kStoredFileFields[] = "fileSize,id,md5Checksum,modifiedDate,parents/id";
const char kCreatedFolderFields[] = "id,modifiedDate,parents/id";
// What a listing gives of each file.
const char kListedFields[] =
    "kind,items(description,fileSize,id,md5Checksum,modifiedDate,properties(key,value),title),"
    "nextPageToken";
const char kTrashedFileFields[] = "id";
// What a listing reply says it is; any other reply is not a listing, however it ends.
const char kFileListKind[] = "drive#fileList";
// How many files one listing request may give.
const char kListPageSize[] = "1000";
// Enough of an unexpected reply to recognise it in the debug log.
const std::size_t kMaxLoggedReplyLength = 200;
// Drive takes metadata and content in one request up to 5 MB; bigger files are uploaded in a
// resumable session.
const long kMultipartUploadLimit = static_cast<long>(oneRequestBytes);
// Separates metadata and content in a multipart upload; a file that holds it is uploaded resumable.
const std::string kMultipartBoundary = "cloud_save_utility_part_7d1c4f0b9a2e";

/**
 * Quotes a value for the Drive query language, where ' ends a string and \ escapes.
 * @param value the text to search for
 * @return the value between single quotes, with \ and ' escaped
 */
std::string QuoteQueryValue(const std::string &value)
{
    std::string quoted = "'";
    for (const char c : value)
    {
        if (c == '\\' || c == '\'')
        {
            quoted += '\\';
        }
        quoted += c;
    }
    return quoted + "'";
}

/** True when Drive refused a request because the user's Drive has no room left. */
bool IsDriveFullError(const std::string &reply)
{
    const std::string reason = ReadErrorReason(reply);
    return reason == "quotaExceeded" || reason == "storageQuotaExceeded";
}

/**
 * Builds the metadata Drive needs to create or update an item.
 * @param file the item's name, description and folder
 * @param mimeType its type
 * @return the metadata as JSON text
 */
std::string BuildMetadata(const FileToStore &file, const std::string &mimeType)
{
    Json parent;
    parent.Add("id", Json(file.parentId));
    Json::Array parents;
    parents.push_back(parent);

    Json meta;
    meta.Add("title", Json(file.title));
    if (!file.description.empty())
    {
        meta.Add("description", Json(file.description));
    }
    meta.Add("parents", Json(parents));
    meta.Add("mimeType", Json(mimeType));
    if (!file.modifiedDate.empty())
    {
        meta.Add("modifiedDate", Json(file.modifiedDate));
    }
    if (mimeType != folderMime)
    {
        // Sent either way, so an upload without the mark takes it off a file that had it.
        Json mark;
        mark.Add("key", Json(cloudOnlyProperty));
        mark.Add("value", Json(file.cloudOnly ? cloudOnlyMarked : cloudOnlyUnmarked));
        mark.Add("visibility", Json("PUBLIC"));
        meta.Add("properties", Json(Json::Array{mark}));
    }
    return meta.Str();
}

/**
 * The query parameter that has Drive take the metadata's modifiedDate, which only an update may
 * set.
 * @param file the file to store
 * @return the parameter; empty for a create or when the file brings no date
 */
std::string ModifiedDateParameter(const FileToStore &file)
{
    return !file.fileId.empty() && !file.modifiedDate.empty() ? "&setModifiedDate=true"
                                                              : std::string();
}

/**
 * Whether a stored file still needs its date: Drive takes modifiedDate only in an update, so a
 * created file gets it in a request of its own.
 * @param file how the file was stored
 * @param stored what Drive answered
 * @return true for a file just created that brings a date
 */
bool NeedsDate(const FileToStore &file, const Json &stored)
{
    return file.fileId.empty() && !file.modifiedDate.empty() && stored.Has("id");
}

/**
 * Logs a date request that failed.
 * @param status the HTTP status, or below zero when no answer came
 * @param reply the body Drive answered with
 */
void NoteDate(long status, const std::string &reply)
{
    // The file is stored either way; it is dated by its upload until it is uploaded again.
    if (!HttpClient::Succeeded(status) || !Json::Parse(reply).Has("id"))
    {
        debugPrintf("NoteDate: the file keeps the time of its upload, status %ld\n", status);
    }
}

/**
 * Describes a failed Drive request for the debug log, from its JSON error reply.
 * @param reply the body Drive answered with
 * @return "reason: message", or the start of the body when it is not a Drive error
 */
std::string DescribeDriveError(const std::string &reply)
{
    const Json error = Json::Parse(reply)["error"];
    if (error.IsEmpty())
    {
        return reply.substr(0, kMaxLoggedReplyLength);
    }
    return ReadErrorReason(reply) + ": " + error["message"].Str();
}

/**
 * Writes content held in memory to a local file, for an upload that must read it from there.
 * @return false when the file could not be written whole
 */
bool WriteLocalFile(const std::string &path, const std::string &content)
{
    FILE *file = std::fopen(path.c_str(), "wb");
    if (file == nullptr)
    {
        return false;
    }
    const bool written = std::fwrite(content.data(), 1, content.size(), file) == content.size();
    return std::fclose(file) == 0 && written;
}
} // namespace

GoogleDrive::GoogleDrive(HttpClient &http, GoogleDeviceAuth &auth, unsigned int parallel,
                         const TransferDisplay &display)
    : m_http(http), m_auth(auth), m_display(display), m_queue(auth, http, parallel), m_full(false),
      m_lastFailureStatus(0)
{
}

bool GoogleDrive::FindFirst(const std::string &query, Json &item)
{
    item = Json();
    const std::string url = std::string(kFilesUrl) + "?q=" + m_http.Escape(query) +
                            "&fields=" + m_http.Escape(kFoundItemFields);
    std::string reply;
    const long status = SendAuthorized(
        m_auth, HttpClient::Headers(), [&](const HttpClient::Headers &withToken, std::string &body)
        { return m_http.Get(url, withToken, body); }, reply);
    if (!HttpClient::Succeeded(status))
    {
        NoteFailure("FindFirst: Could not search", status, reply);
        return false;
    }
    const Json::Array items = Json::Parse(reply)["items"].AsArray();
    if (!items.empty())
    {
        item = items.front();
    }
    return true;
}

bool GoogleDrive::FindFolder(const std::string &title, const std::string &parentId, Json &folder)
{
    return FindFirst("mimeType=" + QuoteQueryValue(folderMime) +
                         " and trashed=false and title=" + QuoteQueryValue(title) + " and " +
                         QuoteQueryValue(parentId) + " in parents",
                     folder);
}

bool GoogleDrive::ListFiles(const std::string &folderId, Json::Array &files)
{
    files.clear();
    const std::string query = QuoteQueryValue(folderId) + " in parents and trashed=false and " +
                              "mimeType!=" + QuoteQueryValue(folderMime);
    const std::string firstPage = std::string(kFilesUrl) + "?maxResults=" + kListPageSize +
                                  "&q=" + m_http.Escape(query) +
                                  "&fields=" + m_http.Escape(kListedFields);
    std::string pageToken;
    do
    {
        const std::string url =
            pageToken.empty() ? firstPage : firstPage + "&pageToken=" + m_http.Escape(pageToken);
        std::string reply;
        const long status = SendAuthorized(
            m_auth, HttpClient::Headers(),
            [&](const HttpClient::Headers &withToken, std::string &body)
            { return m_http.Get(url, withToken, body); }, reply);
        if (!HttpClient::Succeeded(status))
        {
            NoteFailure("ListFiles: Could not list", status, reply);
            return false;
        }
        const Json page = Json::Parse(reply);
        if (page["kind"].Str() != kFileListKind)
        {
            NoteFailure("ListFiles: The answer is not a listing", status, reply);
            return false;
        }
        for (const Json &file : page["items"].AsArray())
        {
            files.push_back(file);
        }
        pageToken = page["nextPageToken"].Str();
    } while (!pageToken.empty());
    return true;
}

Json GoogleDrive::CreateFolder(const std::string &title, const std::string &parentId)
{
    const QueuedRequest request = BuildFolderRequest(title, parentId);
    std::string reply;
    const long status = SendAuthorized(
        m_auth, request.headers, [&](const HttpClient::Headers &withToken, std::string &body)
        { return m_http.Post(request.url, request.body, withToken, body); }, reply, request.retry);
    const Json folder = Json::Parse(reply);
    if (!HttpClient::Succeeded(status) || !folder.Has("id"))
    {
        NoteFailure("CreateFolder: Could not create folder", status, reply);
        return Json();
    }
    debugPrintf("CreateFolder: created %s\n", folder["id"].Str().c_str());
    return folder;
}

QueuedRequest GoogleDrive::BuildFolderRequest(const std::string &title, const std::string &parentId)
{
    QueuedRequest request;
    request.method = "POST";
    request.url = std::string(kFilesUrl) + "?fields=" + m_http.Escape(kCreatedFolderFields);
    request.headers.push_back("Content-Type: " + jsonMime);
    request.headers.push_back("Expect:");
    request.body = BuildMetadata(FileToStore{.title = title, .parentId = parentId}, folderMime);
    // A create sent twice makes two folders, so a lost answer is left to the next run, which
    // looks up the Cloud Save Utility folder at every start.
    request.retry = Retry::OnlyRefused;
    return request;
}

Json GoogleDrive::UploadFile(const std::string &path, const FileToStore &file,
                             const std::string &mimeType)
{
    sysFSStat entry;
    if (sysFsStat(path.c_str(), &entry) != 0)
    {
        debugPrintf("UploadFile: Could not read %s\n", path.c_str());
        return Json();
    }
    std::string content;
    const Json stored = entry.st_size <= kMultipartUploadLimit && ReadWholeFile(path, content) &&
                                content.find(kMultipartBoundary) == std::string::npos
                            ? UploadInOneRequest(path, file, mimeType, content)
                            : UploadResumable(path, file, mimeType, entry.st_size);
    if (NeedsDate(file, stored))
    {
        const QueuedRequest request = BuildDateRequest(file, mimeType, stored["id"].Str());
        std::string reply;
        const long status = SendAuthorized(
            m_auth, request.headers, [&](const HttpClient::Headers &withToken, std::string &body)
            { return m_http.Put(request.url, request.body, withToken, body); }, reply);
        NoteDate(status, reply);
    }
    return stored;
}

QueuedRequest GoogleDrive::BuildDateRequest(const FileToStore &file, const std::string &mimeType,
                                            const std::string &fileId)
{
    FileToStore created = file;
    created.fileId = fileId;
    QueuedRequest request;
    request.method = "PUT";
    request.url = std::string(kFilesUrl) + "/" + fileId +
                  "?setModifiedDate=true&fields=" + m_http.Escape(kStoredFileFields);
    request.headers.push_back("Content-Type: " + jsonMime);
    request.headers.push_back("Expect:");
    // The whole metadata again, so the update cannot take anything else off the file.
    request.body = BuildMetadata(created, mimeType);
    return request;
}

QueuedRequest GoogleDrive::BuildMultipartRequest(const FileToStore &file,
                                                 const std::string &mimeType,
                                                 const std::string &content)
{
    const std::string &fileId = file.fileId;
    QueuedRequest request;
    request.method = fileId.empty() ? "POST" : "PUT";
    request.url = std::string(kUploadUrl) + (fileId.empty() ? std::string() : "/" + fileId) +
                  "?uploadType=multipart" + ModifiedDateParameter(file) +
                  "&fields=" + m_http.Escape(kStoredFileFields);
    request.headers.push_back("Content-Type: multipart/related; boundary=" + kMultipartBoundary);
    request.headers.push_back("Expect:");
    const std::string head = "--" + kMultipartBoundary +
                             "\r\nContent-Type: application/json; charset=UTF-8\r\n\r\n" +
                             BuildMetadata(file, mimeType) + "\r\n--" + kMultipartBoundary +
                             "\r\nContent-Type: " + mimeType + "\r\n\r\n";
    const std::string tail = "\r\n--" + kMultipartBoundary + "--\r\n";
    // Sized once, so the content, which may be megabytes, is copied once.
    request.body.reserve(head.size() + content.size() + tail.size());
    request.body += head;
    request.body += content;
    request.body += tail;
    // A create sent twice makes two files, so it is not sent again when it may have been done;
    // the caller looks for the file on the next run instead.
    request.retry = fileId.empty() ? Retry::OnlyRefused : Retry::AnyTransient;
    return request;
}

Json GoogleDrive::UploadInOneRequest(const std::string &path, const FileToStore &file,
                                     const std::string &mimeType, const std::string &content)
{
    const QueuedRequest request = BuildMultipartRequest(file, mimeType, content);
    m_display.begin(path);
    std::string reply;
    const long status = SendAuthorized(
        m_auth, request.headers,
        [&](const HttpClient::Headers &withToken, std::string &body)
        {
            return request.method == "PUT"
                       ? m_http.Put(request.url, request.body, withToken, body)
                       : m_http.Post(request.url, request.body, withToken, body);
        },
        reply, request.retry);
    if (!HttpClient::Succeeded(status))
    {
        NoteFailure("UploadInOneRequest: Could not upload file", status, reply);
        return Json();
    }
    m_display.end();

    const Json stored = Json::Parse(reply);
    debugPrintf("UploadInOneRequest: stored %s\n", stored["id"].Str().c_str());
    return stored;
}

Json GoogleDrive::UploadResumable(const std::string &path, const FileToStore &file,
                                  const std::string &mimeType, long long size)
{
    const std::string &fileId = file.fileId;
    const std::string meta = BuildMetadata(file, mimeType);
    std::ostringstream announcedSize;
    announcedSize << "X-Upload-Content-Length: " << size;
    HttpClient::Headers sessionHeaders;
    sessionHeaders.push_back("Content-Type: application/json");
    sessionHeaders.push_back("X-Upload-Content-Type: " + mimeType);
    sessionHeaders.push_back(announcedSize.str());
    sessionHeaders.push_back("Expect:");
    const std::string sessionUrl = std::string(kUploadUrl) +
                                   (fileId.empty() ? std::string() : "/" + fileId) +
                                   "?uploadType=resumable" + ModifiedDateParameter(file) +
                                   "&fields=" + m_http.Escape(kStoredFileFields);

    std::string sessionReply;
    const long sessionStatus = SendAuthorized(
        m_auth, sessionHeaders,
        [&](const HttpClient::Headers &withToken, std::string &body)
        {
            return fileId.empty() ? m_http.Post(sessionUrl, meta, withToken, body)
                                  : m_http.Put(sessionUrl, meta, withToken, body);
        },
        sessionReply);
    if (!HttpClient::Succeeded(sessionStatus))
    {
        NoteFailure("UploadResumable: Could not start the upload session", sessionStatus,
                    sessionReply);
        return Json();
    }

    std::ostringstream contentSize;
    contentSize << "Content-Length: " << size;
    HttpClient::Headers contentHeaders;
    contentHeaders.push_back("Content-Type: " + mimeType);
    contentHeaders.push_back(contentSize.str());
    contentHeaders.push_back("Expect:");
    contentHeaders.push_back("Accept:");
    contentHeaders.push_back("Accept-Encoding: gzip");
    // Drive names the address of the session's content in the Location header.
    const std::string contentUrl = m_http.Location();

    m_display.begin(path);
    std::string reply;
    const long status = SendAuthorized(
        m_auth, contentHeaders, [&](const HttpClient::Headers &withToken, std::string &body)
        { return m_http.Upload(contentUrl, withToken, path, m_display.progress, body); }, reply);
    if (!HttpClient::Succeeded(status))
    {
        NoteFailure("UploadResumable: Could not upload file", status, reply);
        return Json();
    }

    const Json stored = Json::Parse(reply);
    if (stored.Has("id"))
    {
        debugPrintf("UploadResumable: stored %s\n", stored["id"].Str().c_str());
    }
    else
    {
        debugPrintf("UploadResumable: Resource id not found\n");
    }
    return stored;
}

bool GoogleDrive::DownloadFile(const std::string &fileId, const std::string &localPath)
{
    // alt=media answers with the content itself, so one request is enough.
    const std::string url = std::string(kFilesUrl) + "/" + fileId + "?alt=media";
    m_display.begin(localPath);
    // The content goes to the file, so this reply stays empty.
    std::string unusedReply;
    const long status = SendAuthorized(
        m_auth, HttpClient::Headers(), [&](const HttpClient::Headers &withToken, std::string &)
        { return m_http.Download(url, withToken, localPath, m_display.progress); }, unusedReply);
    if (!HttpClient::Succeeded(status))
    {
        NoteFailure("DownloadFile: Could not download file", status, unusedReply);
        return false;
    }
    return true;
}

bool GoogleDrive::TrashFile(const std::string &fileId)
{
    const QueuedRequest request = BuildTrashRequest(fileId);
    std::string reply;
    const long status = SendAuthorized(
        m_auth, request.headers, [&](const HttpClient::Headers &withToken, std::string &body)
        { return m_http.Post(request.url, request.body, withToken, body); }, reply, request.retry);
    return FinishTrash(fileId, status, reply);
}

QueuedRequest GoogleDrive::BuildTrashRequest(const std::string &fileId)
{
    QueuedRequest request;
    request.method = "POST";
    request.url = std::string(kFilesUrl) + "/" + fileId +
                  "/trash?fields=" + m_http.Escape(kTrashedFileFields);
    request.headers.push_back("Expect:");
    // Trashing twice leaves the file in the trash all the same, so it is safe to send again.
    request.retry = Retry::AnyTransient;
    return request;
}

bool GoogleDrive::FinishTrash(const std::string &fileId, long status, const std::string &reply)
{
    if (!TrashLeftFileOut(status))
    {
        NoteFailure("TrashFile: Could not trash file", status, reply);
        return false;
    }
    debugPrintf("TrashFile: %s out of the cloud (%ld)\n", fileId.c_str(), status);
    return true;
}

void GoogleDrive::QueueTrash(const std::string &fileId, const Trashed &done)
{
    const QueuedRequest trash = BuildTrashRequest(fileId);
    m_queue.Add(
        [trash](QueuedRequest &request)
        {
            request = trash;
            return AuthorizedQueue::Prepared::Send;
        },
        [this, fileId, done](long status, const std::string &reply)
        { done(FinishTrash(fileId, status, reply)); });
}

void GoogleDrive::QueueFile(const std::string &path, const PrepareFile &prepare, const Done &done)
{
    // Filled in when the file's turn comes; its date may need a request of its own afterwards.
    const std::shared_ptr<FileToStore> file = std::make_shared<FileToStore>();
    m_queue.Add(
        [this, path, prepare, done, file](QueuedRequest &request)
        {
            ContentToStore content;
            if (!prepare(*file, content))
            {
                return AuthorizedQueue::Prepared::Refused;
            }
            if (!content.inMemory)
            {
                sysFSStat entry;
                content.inMemory = sysFsStat(path.c_str(), &entry) == 0 &&
                                   entry.st_size <= kMultipartUploadLimit &&
                                   ReadWholeFile(path, content.data);
            }
            // Drive takes at most oneRequestBytes in one request, content made in memory too.
            const bool oneRequest = content.inMemory && content.data.size() <= oneRequestBytes &&
                                    content.data.find(kMultipartBoundary) == std::string::npos;
            if (!oneRequest)
            {
                // A resumable upload reads the file, which content made in memory must be written
                // to.
                if (content.inMemory && !WriteLocalFile(path, content.data))
                {
                    debugPrintf("QueueFile: %s cannot be written\n", path.c_str());
                    return AuthorizedQueue::Prepared::Refused;
                }
                m_resumable.push_back(ResumableFile{path, *file, done});
                return AuthorizedQueue::Prepared::Elsewhere;
            }
            request = BuildMultipartRequest(*file, octetMime, content.data);
            return AuthorizedQueue::Prepared::Send;
        },
        [this, done, file](long status, const std::string &reply)
        {
            const Json stored =
                FinishQueued("QueueFile: Could not upload file", status, reply, done);
            if (NeedsDate(*file, stored))
            {
                QueueDate(*file, stored["id"].Str());
            }
        });
}

void GoogleDrive::QueueDate(const FileToStore &file, const std::string &fileId)
{
    const QueuedRequest dated = BuildDateRequest(file, octetMime, fileId);
    m_queue.Add(
        [dated](QueuedRequest &request)
        {
            request = dated;
            return AuthorizedQueue::Prepared::Send;
        },
        [](long status, const std::string &reply) { NoteDate(status, reply); });
}

void GoogleDrive::RunQueue(const Stop &stop)
{
    // The app may run the queue again later, by when the user may have made room.
    m_full = false;
    m_queue.Run(stop);
    // A callback may queue more, so the loop goes over a list of its own.
    std::vector<ResumableFile> resumable;
    resumable.swap(m_resumable);
    for (const ResumableFile &queued : resumable)
    {
        if (stop())
        {
            break;
        }
        queued.done(UploadFile(queued.path, queued.file, octetMime));
    }
}

Json GoogleDrive::FinishQueued(const char *what, long status, const std::string &reply,
                               const Done &done)
{
    Json item = Json::Parse(reply);
    if (!HttpClient::Succeeded(status) || !item.Has("id"))
    {
        NoteFailure(what, status, reply);
        item = Json();
    }
    done(item);
    return item;
}

void GoogleDrive::NoteFailure(const char *what, long status, const std::string &reply)
{
    debugPrintf("%s..%ld %s\n", what, status, DescribeDriveError(reply).c_str());
    m_lastFailureStatus = status;
    if (IsDriveFullError(reply))
    {
        m_full = true;
    }
}

bool GoogleDrive::Account(DriveAccount &account)
{
    account = DriveAccount{};
    const std::string url = std::string(kAboutUrl) + "?fields=" + m_http.Escape(kAccountFields);
    std::string reply;
    const long status = SendAuthorized(
        m_auth, HttpClient::Headers(), [&](const HttpClient::Headers &withToken, std::string &body)
        { return m_http.Get(url, withToken, body); }, reply);
    if (!HttpClient::Succeeded(status))
    {
        NoteFailure("Account: Could not ask", status, reply);
        return false;
    }
    // Drive gives the counts as text, as JSON numbers lose large ones.
    const Json about = Json::Parse(reply);
    const std::optional<unsigned long long> used =
        ParseNumber<unsigned long long>(about["quotaBytesUsedAggregate"].Str());
    // A storage without a limit has no total.
    const std::string totalText = about["quotaBytesTotal"].Str();
    const std::optional<unsigned long long> total =
        totalText.empty() ? std::optional<unsigned long long>(0)
                          : ParseNumber<unsigned long long>(totalText);
    if (!used || !total)
    {
        debugPrintf("Account: The reply has no use or size\n");
        return false;
    }
    account.used = *used;
    account.total = *total;
    // Never logged: the address is the user's own.
    account.displayName = about["user"]["displayName"].Str();
    account.emailAddress = about["user"]["emailAddress"].Str();
    return true;
}

bool GoogleDrive::IsFull() const
{
    return m_full;
}

Failure GoogleDrive::LastFailure() const
{
    if (m_lastFailureStatus == HttpClient::kLocalError)
    {
        return Failure::LocalFile;
    }
    return m_lastFailureStatus < 0 ? Failure::Unreachable : Failure::Refused;
}
