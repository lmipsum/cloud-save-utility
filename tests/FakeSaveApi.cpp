// SPDX-License-Identifier: GPL-3.0-or-later
#include "FakeSaveApi.h"

#include <algorithm>
#include <cstring>

FakeSaveApi fakeSaveApi;

void FakeSaveApi::Reset()
{
    *this = FakeSaveApi();
}

namespace
{
/** Lists the save's files into the status callback's list, as far as the buffer holds them. */
void ListFiles(sysSaveBufferSettings *buffer, sysSaveStatusIn &in)
{
    sysSaveFileStatus *list = static_cast<sysSaveFileStatus *>(buffer->buffer);
    in.totalFiles = static_cast<u32>(fakeSaveApi.files.size());
    in.numFiles = 0;
    for (const auto &file : fakeSaveApi.files)
    {
        if (in.numFiles == buffer->maxFiles)
        {
            break;
        }
        sysSaveFileStatus &status = list[in.numFiles++];
        std::memset(&status, 0, sizeof status);
        status.fileType = file.second.type;
        status.fileSize = file.second.content.size();
        std::strncpy(status.filename, file.first.c_str(), SYS_SAVE_MAX_FILE_NAME);
    }
    in.fileList = list;
}

/** Takes the file callback's steps until it is done; false when it stopped with an error. */
bool TakeSteps(sysSaveFileCallback fileCb, sysSaveCallbackResult &result)
{
    sysSaveFileIn in;
    std::memset(&in, 0, sizeof in);
    for (;;)
    {
        sysSaveFileOut out;
        std::memset(&out, 0, sizeof out);
        fileCb(&result, &in, &out);
        if (result.result == SYS_SAVE_CALLBACK_RESULT_DONE)
        {
            return true;
        }
        if (result.result != SYS_SAVE_CALLBACK_RESULT_CONTINUE)
        {
            return false;
        }
        const std::string name = out.filename;
        in.previousOperationResultSize = 0;
        switch (out.fileOperation)
        {
        case SYS_SAVE_FILE_OPERATION_READ:
        {
            const std::string &content = fakeSaveApi.files[name].content;
            const std::size_t size = std::min<std::size_t>(content.size(), out.bufferSize);
            std::memcpy(out.buffer, content.data(), size);
            in.previousOperationResultSize = static_cast<u32>(size);
            fakeSaveApi.steps.push_back("read " + name);
            break;
        }
        case SYS_SAVE_FILE_OPERATION_WRITE:
            fakeSaveApi.files[name] = FakeSaveApi::File{
                std::string(static_cast<const char *>(out.buffer), out.size), out.fileType};
            fakeSaveApi.steps.push_back("write " + name);
            break;
        case SYS_SAVE_FILE_OPERATION_DELETE:
            fakeSaveApi.files.erase(name);
            fakeSaveApi.steps.push_back("delete " + name);
            break;
        }
    }
}
} // namespace

s32 sysSaveAutoLoad2(s32, const char *, sysSaveErrorDialogMode, sysSaveBufferSettings *buffer,
                     sysSaveStatusCallback statusCb, sysSaveFileCallback fileCb,
                     sys_mem_container_t, void *user_data)
{
    if (fakeSaveApi.broken)
    {
        return static_cast<s32>(SYS_SAVE_RETURN_ERROR_CORRUPTED);
    }
    sysSaveCallbackResult result;
    std::memset(&result, 0, sizeof result);
    result.user_data = user_data;
    sysSaveStatusIn in;
    std::memset(&in, 0, sizeof in);
    sysSaveStatusOut out;
    std::memset(&out, 0, sizeof out);
    in.isNew = fakeSaveApi.exists ? 0 : 1;
    ListFiles(buffer, in);
    statusCb(&result, &in, &out);
    if (result.result != SYS_SAVE_CALLBACK_RESULT_CONTINUE || !TakeSteps(fileCb, result))
    {
        return static_cast<s32>(SYS_SAVE_RETURN_ERROR_CALLBACK);
    }
    return SYS_SAVE_RETURN_DONE;
}

s32 sysSaveAutoSave2(s32, const char *, sysSaveErrorDialogMode, sysSaveBufferSettings *buffer,
                     sysSaveStatusCallback statusCb, sysSaveFileCallback fileCb,
                     sys_mem_container_t, void *user_data)
{
    sysSaveCallbackResult result;
    std::memset(&result, 0, sizeof result);
    result.user_data = user_data;
    sysSaveStatusIn in;
    std::memset(&in, 0, sizeof in);
    sysSaveStatusOut out;
    std::memset(&out, 0, sizeof out);
    in.isNew = fakeSaveApi.exists ? 0 : 1;
    ListFiles(buffer, in);
    statusCb(&result, &in, &out);
    if (result.result != SYS_SAVE_CALLBACK_RESULT_CONTINUE)
    {
        return static_cast<s32>(SYS_SAVE_RETURN_ERROR_CALLBACK);
    }
    fakeSaveApi.recreated = out.recreateMode == SYS_SAVE_RECREATE_MODE_DELETE;
    if (fakeSaveApi.recreated)
    {
        fakeSaveApi.files.clear();
    }
    if (!TakeSteps(fileCb, result))
    {
        return static_cast<s32>(SYS_SAVE_RETURN_ERROR_CALLBACK);
    }
    fakeSaveApi.exists = true;
    fakeSaveApi.broken = false;
    fakeSaveApi.title = out.setParam != nullptr ? out.setParam->title : "";
    return SYS_SAVE_RETURN_DONE;
}
