// SPDX-License-Identifier: MIT
// Copyright (c) 2011 PSL1GHT Development Team
// Stands in for PSL1GHT's <sysutil/save.h> when the app's code is built for the tests on a PC: the
// save API's names and types the app uses, as PSL1GHT declares them. The calls are the tests' own
// (FakeSaveApi.h).
#pragma once

#include <ctime>

#include <ppu-types.h>
#include <sys/memory.h>

#define SYS_SAVE_MAX_FILE_NAME 13
#define SYS_SAVE_MAX_TITLE 128
#define SYS_SAVE_MAX_SUBTITLE 128
#define SYS_SAVE_MAX_DETAIL 1024
#define SYS_SAVE_MAX_LIST_PARAMETER 8
#define SYS_SAVE_MAX_DIRECTORY_NAME 32
#define SYS_SAVE_MAX_PROTECTED_FILE_ID 16

#define SYS_SAVE_CURRENT_VERSION 0

#define SYS_SAVE_CALLBACK_RESULT_DONE 1
#define SYS_SAVE_CALLBACK_RESULT_CONTINUE 0
#define SYS_SAVE_CALLBACK_RESULT_ERROR -2
#define SYS_SAVE_CALLBACK_RESULT_NOT_FOUND -4

#define SYS_SAVE_RETURN_DONE 0
#define SYS_SAVE_RETURN_ERROR 0x8002b400
#define SYS_SAVE_RETURN_ERROR_CALLBACK (SYS_SAVE_RETURN_ERROR | 1)
#define SYS_SAVE_RETURN_ERROR_CORRUPTED (SYS_SAVE_RETURN_ERROR | 6)

typedef enum
{
    SYS_SAVE_FILETYPE_PROTECTED_FILE = 0,
    SYS_SAVE_FILETYPE_STANDARD_FILE,
    SYS_SAVE_FILETYPE_CONTENT_ICON0,
    SYS_SAVE_FILETYPE_CONTENT_ICON1,
    SYS_SAVE_FILETYPE_CONTENT_PIC1,
    SYS_SAVE_FILETYPE_CONTENT_SND0,
} sysSaveFileType;

typedef enum
{
    SYS_SAVE_RECREATE_MODE_OVERWRITE_CORRUPTED = 0,
    SYS_SAVE_RECREATE_MODE_OVERWRITE_NOT_CORRUPTED,
    SYS_SAVE_RECREATE_MODE_DELETE
} sysSaveRecreateMode;

typedef enum
{
    SYS_SAVE_FILE_OPERATION_READ = 0,
    SYS_SAVE_FILE_OPERATION_WRITE,
    SYS_SAVE_FILE_OPERATION_DELETE,
} sysSaveFileOperation;

typedef enum
{
    SYS_SAVE_ERROR_DIALOG_NONE = 0,
    SYS_SAVE_ERROR_DIALOG_SHOW,
    SYS_SAVE_ERROR_DIALOG_SHOW_ONCE,
} sysSaveErrorDialogMode;

typedef struct
{
    u32 maxDirectories;
    u32 maxFiles;
    u32 reserved[6];
    u32 bufferSize;
    void *buffer;
} sysSaveBufferSettings;

typedef struct
{
    s32 result;
    u32 incrementProgress;
    s32 missingSpaceKB;
    char *customErrorMessage;
    void *user_data;
} sysSaveCallbackResult;

typedef struct
{
    time_t atime;
    time_t mtime;
    time_t ctime;
    char directoryName[SYS_SAVE_MAX_DIRECTORY_NAME];
} sysSaveDirectoryStatus;

typedef struct
{
    char title[SYS_SAVE_MAX_TITLE];
    char subtitle[SYS_SAVE_MAX_SUBTITLE];
    char detail[SYS_SAVE_MAX_DETAIL];
    u32 copyProtected;
    u32 parentalLevel;
    char listParameter[SYS_SAVE_MAX_LIST_PARAMETER];
    u8 reserved[256];
} sysSaveSystemFileParam;

typedef struct
{
    sysSaveFileType fileType;
    u8 reserved1[4];
    u64 fileSize;
    time_t atime;
    time_t mtime;
    time_t ctime;
    char filename[SYS_SAVE_MAX_FILE_NAME];
    u8 reserved2[3];
} sysSaveFileStatus;

typedef struct
{
    s32 freeSpaceKB;
    u32 isNew;
    sysSaveDirectoryStatus directoryStatus;
    sysSaveSystemFileParam getParam;
    u32 bindingInformation;
    s32 sizeKB;
    s32 systemSizeKB;
    u32 totalFiles;
    u32 numFiles;
    sysSaveFileStatus *fileList;
    u8 reserved[64];
} sysSaveStatusIn;

typedef struct
{
    sysSaveSystemFileParam *setParam;
    sysSaveRecreateMode recreateMode;
    void *reserved;
} sysSaveStatusOut;

typedef struct
{
    u32 previousOperationResultSize;
    u8 reserved[64];
} sysSaveFileIn;

typedef struct
{
    sysSaveFileOperation fileOperation;
    void *reserved;
    sysSaveFileType fileType;
    u8 protectedFileID[SYS_SAVE_MAX_PROTECTED_FILE_ID];
    char *filename;
    u32 offset;
    u32 size;
    u32 bufferSize;
    void *buffer;
} sysSaveFileOut;

typedef void (*sysSaveStatusCallback)(sysSaveCallbackResult *result, sysSaveStatusIn *in,
                                      sysSaveStatusOut *out);
typedef void (*sysSaveFileCallback)(sysSaveCallbackResult *result, sysSaveFileIn *in,
                                    sysSaveFileOut *out);

s32 sysSaveAutoLoad2(s32 version, const char *directoryName, sysSaveErrorDialogMode errorDialogMode,
                     sysSaveBufferSettings *bufferSettings, sysSaveStatusCallback statusCb,
                     sysSaveFileCallback fileCb, sys_mem_container_t container, void *user_data);
s32 sysSaveAutoSave2(s32 version, const char *directoryName, sysSaveErrorDialogMode errorDialogMode,
                     sysSaveBufferSettings *bufferSettings, sysSaveStatusCallback statusCb,
                     sysSaveFileCallback fileCb, sys_mem_container_t container, void *user_data);
