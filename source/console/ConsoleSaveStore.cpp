// SPDX-License-Identifier: GPL-3.0-or-later
#include "console/ConsoleSaveStore.h"

#include "console/SystemModule.h"
#include "log/DebugLog.h"
#include "csu_paths.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <sys/memory.h>
#include <sysmodule/sysmodule.h>
#include <sysutil/save.h>

namespace
{
const char kSaveFolder[] = CSU_USER_SAVE_FOLDER;
// What the Saved Data Utility shows of the save besides its icon: the app's title.
const char kSaveTitle[] = "Cloud Save Utility";
// Far more files than the save holds: the sign-in, the sync state and the lists of every view.
const u32 kMaxFiles = 64;
// The room the save API works in, apart from the app's own memory.
const size_t kContainerBytes = 5 * 1024 * 1024;
// The key the system encrypts the protected files with: any 16 bytes, the same at every run.
const u8 kProtectedFileId[SYS_SAVE_MAX_PROTECTED_FILE_ID] = {'C', 'S', 'U', 'T', '0', '0', '0', '0',
                                                             '1', '-', 'D', 'A', 'T', 'A', 0,   0};

/** A file's name as the system lists it, which need not be NUL-ended. */
std::string FileName(const sysSaveFileStatus &file)
{
    const char *end = std::find(file.filename, file.filename + SYS_SAVE_MAX_FILE_NAME, '\0');
    return std::string(file.filename, end);
}

/** Whether a listed file is one of the app's own, rather than the save's icon or picture. */
bool IsAppFile(const sysSaveFileStatus &file)
{
    return file.fileType == SYS_SAVE_FILETYPE_PROTECTED_FILE ||
           file.fileType == SYS_SAVE_FILETYPE_STANDARD_FILE;
}

/**
 * The icon the Saved Data Utility shows for the save.
 * @param path the icon's file
 * @return its bytes; empty when it cannot be read
 */
std::string ReadIcon(const std::string &path)
{
    std::string icon;
    std::FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr)
    {
        return icon;
    }
    char piece[4096];
    for (std::size_t read; (read = std::fread(piece, 1, sizeof piece, file)) > 0;)
    {
        icon.append(piece, read);
    }
    std::fclose(file);
    return icon;
}

/** The save API's memory container and its list buffer, for one call. */
class SaveCall
{
  public:
    SaveCall() : m_module(SYSMODULE_SAVEDATA), m_list(kMaxFiles)
    {
        m_containerMade = sysMemContainerCreate(&m_container, kContainerBytes) == 0;
        std::memset(&m_buffer, 0, sizeof m_buffer);
        m_buffer.maxFiles = kMaxFiles;
        m_buffer.bufferSize = static_cast<u32>(m_list.size() * sizeof(sysSaveFileStatus));
        m_buffer.buffer = m_list.data();
    }

    ~SaveCall()
    {
        if (m_containerMade)
        {
            sysMemContainerDestroy(m_container);
        }
    }

    SaveCall(const SaveCall &) = delete;
    SaveCall &operator=(const SaveCall &) = delete;

    /** Whether the call can be made: the module loaded and the container made. */
    bool Ready() const
    {
        return m_module.Loaded() && m_containerMade;
    }

    sysSaveBufferSettings *Buffer()
    {
        return &m_buffer;
    }

    sys_mem_container_t Container() const
    {
        return m_container;
    }

  private:
    const SystemModule m_module;
    std::vector<sysSaveFileStatus> m_list;
    sysSaveBufferSettings m_buffer;
    sys_mem_container_t m_container = 0;
    bool m_containerMade = false;
};

/** What a load is at, between the save API's calls. */
struct LoadRun
{
    std::map<std::string, SaveFile> *files;
    std::vector<sysSaveFileStatus> listed;
    std::size_t next = 0;
    /** The file the last call read, its kind, and the room it read it into. */
    std::string reading;
    SaveFileKind readingKind = SaveFileKind::Plain;
    std::vector<char> buffer;
    bool missing = false;
};

/** The save API's status callback of a load: lists the app's files to read. */
void LoadStatus(sysSaveCallbackResult *result, sysSaveStatusIn *in, sysSaveStatusOut *out)
{
    LoadRun &run = *static_cast<LoadRun *>(result->user_data);
    if (in->isNew)
    {
        run.missing = true;
        result->result = SYS_SAVE_CALLBACK_RESULT_NOT_FOUND;
        return;
    }
    // A list the buffer could not hold whole would read the save in part.
    if (in->totalFiles != in->numFiles)
    {
        result->result = SYS_SAVE_CALLBACK_RESULT_ERROR;
        return;
    }
    for (u32 i = 0; i < in->numFiles; ++i)
    {
        if (IsAppFile(in->fileList[i]))
        {
            run.listed.push_back(in->fileList[i]);
        }
    }
    out->setParam = nullptr;
    out->recreateMode = SYS_SAVE_RECREATE_MODE_OVERWRITE_CORRUPTED;
    result->result = SYS_SAVE_CALLBACK_RESULT_CONTINUE;
}

/** The save API's file callback of a load: keeps the file last read, then asks for the next. */
void LoadFile(sysSaveCallbackResult *result, sysSaveFileIn *in, sysSaveFileOut *out)
{
    LoadRun &run = *static_cast<LoadRun *>(result->user_data);
    if (!run.reading.empty())
    {
        const std::size_t read =
            std::min<std::size_t>(in->previousOperationResultSize, run.buffer.size());
        (*run.files)[run.reading] = SaveFile{std::string(run.buffer.data(), read), run.readingKind};
        run.reading.clear();
    }
    if (run.next == run.listed.size())
    {
        result->result = SYS_SAVE_CALLBACK_RESULT_DONE;
        return;
    }
    const sysSaveFileStatus &file = run.listed[run.next++];
    run.reading = FileName(file);
    run.readingKind = file.fileType == SYS_SAVE_FILETYPE_PROTECTED_FILE ? SaveFileKind::Protected
                                                                        : SaveFileKind::Plain;
    // A room of a byte at least, as an empty file is read too.
    run.buffer.assign(std::max<std::size_t>(1, file.fileSize), '\0');
    std::memset(out, 0, sizeof *out);
    out->fileOperation = SYS_SAVE_FILE_OPERATION_READ;
    out->fileType = file.fileType;
    std::memcpy(out->protectedFileID, kProtectedFileId, sizeof kProtectedFileId);
    out->filename = const_cast<char *>(run.reading.c_str());
    out->size = static_cast<u32>(file.fileSize);
    out->bufferSize = static_cast<u32>(run.buffer.size());
    out->buffer = run.buffer.data();
    result->result = SYS_SAVE_CALLBACK_RESULT_CONTINUE;
}

/** What a store is at, between the save API's calls. */
struct StoreRun
{
    const std::string *iconFile;
    const std::vector<SaveFileWrite> *writes;
    const std::vector<std::string> *removes;
    bool broken;
    sysSaveSystemFileParam param;
    /**
     * The steps left: the icon, read only when the save lacks it, each write, then each delete of
     * a file the save has, of the kind the system lists it as.
     */
    std::string icon{};
    bool writeIcon = false;
    std::map<std::string, sysSaveFileType> present{};
    std::size_t next = 0;
    /** The file of the step last handed to the system, which a failed store tells. */
    std::string last{};
};

/**
 * The save API's status callback of a store: notes the files the save has and whether it lacks
 * its icon, and sets its parameters.
 */
void StoreStatus(sysSaveCallbackResult *result, sysSaveStatusIn *in, sysSaveStatusOut *out)
{
    StoreRun &run = *static_cast<StoreRun *>(result->user_data);
    // A list the buffer could not hold whole would leave out files the store is to delete.
    if (in->totalFiles != in->numFiles)
    {
        result->result = SYS_SAVE_CALLBACK_RESULT_ERROR;
        return;
    }
    bool hasIcon = false;
    // A save made anew holds none of its files any more.
    for (u32 i = 0; i < in->numFiles && !in->isNew && !run.broken; ++i)
    {
        hasIcon = hasIcon || in->fileList[i].fileType == SYS_SAVE_FILETYPE_CONTENT_ICON0;
        if (IsAppFile(in->fileList[i]))
        {
            run.present[FileName(in->fileList[i])] = in->fileList[i].fileType;
        }
    }
    if (!hasIcon)
    {
        run.icon = ReadIcon(*run.iconFile);
    }
    run.writeIcon = !run.icon.empty();
    out->setParam = &run.param;
    out->recreateMode =
        run.broken ? SYS_SAVE_RECREATE_MODE_DELETE : SYS_SAVE_RECREATE_MODE_OVERWRITE_CORRUPTED;
    result->result = SYS_SAVE_CALLBACK_RESULT_CONTINUE;
}

/** Points a file step at a text: its content is written as it is. */
void WriteStep(sysSaveFileOut *out, sysSaveFileType type, const std::string &name,
               const std::string &content)
{
    out->fileOperation = SYS_SAVE_FILE_OPERATION_WRITE;
    out->fileType = type;
    out->filename = const_cast<char *>(name.c_str());
    out->size = static_cast<u32>(content.size());
    out->bufferSize = static_cast<u32>(content.size());
    out->buffer = const_cast<char *>(content.data());
}

/** The save API's file callback of a store: hands the system the next step. */
void StoreFile(sysSaveCallbackResult *result, sysSaveFileIn *, sysSaveFileOut *out)
{
    StoreRun &run = *static_cast<StoreRun *>(result->user_data);
    std::memset(out, 0, sizeof *out);
    std::memcpy(out->protectedFileID, kProtectedFileId, sizeof kProtectedFileId);
    result->result = SYS_SAVE_CALLBACK_RESULT_CONTINUE;
    if (run.writeIcon)
    {
        run.writeIcon = false;
        run.last = CONSOLE_ICON_FILE;
        WriteStep(out, SYS_SAVE_FILETYPE_CONTENT_ICON0, run.last, run.icon);
        return;
    }
    while (run.next < run.writes->size() + run.removes->size())
    {
        const std::size_t step = run.next++;
        if (step < run.writes->size())
        {
            const SaveFileWrite &write = (*run.writes)[step];
            run.last = write.name;
            WriteStep(out,
                      write.kind == SaveFileKind::Protected ? SYS_SAVE_FILETYPE_PROTECTED_FILE
                                                            : SYS_SAVE_FILETYPE_STANDARD_FILE,
                      write.name, write.content);
            return;
        }
        // A file staged and deleted again before the save had it is no step.
        const std::string &name = (*run.removes)[step - run.writes->size()];
        const auto listed = run.present.find(name);
        if (listed != run.present.end())
        {
            run.last = name;
            out->fileOperation = SYS_SAVE_FILE_OPERATION_DELETE;
            out->fileType = listed->second;
            out->filename = const_cast<char *>(name.c_str());
            return;
        }
    }
    result->result = SYS_SAVE_CALLBACK_RESULT_DONE;
}
} // namespace

ConsoleSaveStore::ConsoleSaveStore(const std::string &iconFile) : m_iconFile(iconFile) {}

SaveLoad ConsoleSaveStore::Load(std::map<std::string, SaveFile> &files)
{
    files.clear();
    m_broken = false;
    SaveCall call;
    if (!call.Ready())
    {
        debugPrintf("ConsoleSaveStore::Load: the save API cannot be used\n");
        return SaveLoad::Unknown;
    }
    LoadRun run;
    run.files = &files;
    const s32 loaded =
        sysSaveAutoLoad2(SYS_SAVE_CURRENT_VERSION, kSaveFolder, SYS_SAVE_ERROR_DIALOG_NONE,
                         call.Buffer(), LoadStatus, LoadFile, call.Container(), &run);
    if (loaded == SYS_SAVE_RETURN_DONE)
    {
        return SaveLoad::Loaded;
    }
    files.clear();
    // A missing save is a user who never signed in. Only the system's word that the save is broken
    // lets the next store make it anew; any other failure, as of the disk, leaves its content
    // unknown.
    // The error codes are unsigned, the call's result signed.
    const bool corrupted = static_cast<u32>(loaded) == SYS_SAVE_RETURN_ERROR_CORRUPTED;
    const SaveLoad failed = run.missing ? SaveLoad::Missing
                            : corrupted ? SaveLoad::Broken
                                        : SaveLoad::Unknown;
    m_broken = failed == SaveLoad::Broken;
    debugPrintf("ConsoleSaveStore::Load: %s (%08x)\n",
                failed == SaveLoad::Missing  ? "no save"
                : failed == SaveLoad::Broken ? "broken save"
                                             : "save not read",
                static_cast<unsigned int>(loaded));
    return failed;
}

bool ConsoleSaveStore::Store(const std::vector<SaveFileWrite> &writes,
                             const std::vector<std::string> &removes)
{
    SaveCall call;
    if (!call.Ready())
    {
        debugPrintf("ConsoleSaveStore::Store: the save API cannot be used\n");
        return false;
    }
    StoreRun run{&m_iconFile, &writes, &removes, m_broken, {}};
    std::memset(&run.param, 0, sizeof run.param);
    std::strncpy(run.param.title, kSaveTitle, sizeof run.param.title - 1);
    // Copied to another user or a USB device, the sign-in would go with it.
    run.param.copyProtected = 1;
    const s32 stored =
        sysSaveAutoSave2(SYS_SAVE_CURRENT_VERSION, kSaveFolder, SYS_SAVE_ERROR_DIALOG_NONE,
                         call.Buffer(), StoreStatus, StoreFile, call.Container(), &run);
    if (stored != SYS_SAVE_RETURN_DONE)
    {
        debugPrintf("ConsoleSaveStore::Store: %08x, last file %s\n",
                    static_cast<unsigned int>(stored),
                    run.last.empty() ? "none" : run.last.c_str());
        return false;
    }
    m_broken = false;
    return true;
}
