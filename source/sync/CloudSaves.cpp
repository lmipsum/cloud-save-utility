// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/CloudSaves.h"

#include "log/DebugLog.h"
#include "sync/Tar.h"
#include "text/ParseNumber.h"
#include "save_folder_name.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace
{
/** A text on one line: its line breaks become spaces. */
std::string OneLine(std::string text)
{
    std::replace(text.begin(), text.end(), '\n', ' ');
    std::replace(text.begin(), text.end(), '\r', ' ');
    return text;
}

// A save's archive in the cloud is named after the save folder.
const char kArchiveSuffix[] = ".tar";
const std::size_t kArchiveSuffixLength = sizeof kArchiveSuffix - 1;

/**
 * The save an archive title names; empty when the title is not a save archive, names a folder that
 * would not stay in the savedata directory, or names the app's own save
 * (save_folder_is_app_save()), which goes nowhere through the cloud.
 */
std::string SaveName(const std::string &title)
{
    if (title.size() <= kArchiveSuffixLength ||
        title.compare(title.size() - kArchiveSuffixLength, kArchiveSuffixLength, kArchiveSuffix) !=
            0)
    {
        return std::string();
    }
    const std::string name = title.substr(0, title.size() - kArchiveSuffixLength);
    return IsArchivableName(name) && !save_folder_is_app_save(name.data(), name.size())
               ? name
               : std::string();
}
/** Whether a listed file carries the cloud-only mark. */
bool IsMarkedCloudOnly(const Json &file)
{
    for (const Json &property : file["properties"].AsArray())
    {
        if (property["key"].Str() == cloudOnlyProperty &&
            property["value"].Str() == cloudOnlyMarked)
        {
            return true;
        }
    }
    return false;
}
} // namespace

std::string ArchiveTitle(const std::string &save)
{
    return save + kArchiveSuffix;
}

std::string DescribeSave(const SaveTexts &texts)
{
    return OneLine(texts.title) + '\n' + OneLine(texts.subtitle) + '\n' + texts.detail;
}

SaveTexts ReadDescription(const std::string &description)
{
    const std::size_t titleEnd = description.find('\n');
    const std::size_t subtitleEnd =
        titleEnd == std::string::npos ? std::string::npos : description.find('\n', titleEnd + 1);
    // An older description is the title alone, which may run over two lines itself.
    if (subtitleEnd == std::string::npos)
    {
        return SaveTexts{.title = OneLine(description)};
    }
    return SaveTexts{description.substr(0, titleEnd),
                     description.substr(titleEnd + 1, subtitleEnd - titleEnd - 1),
                     description.substr(subtitleEnd + 1)};
}

bool ListCloudSaves(CloudStorage &cloud, const std::string &folderId, const SyncState &state,
                    std::map<std::string, CloudSave> &saves)
{
    saves.clear();
    Json::Array files;
    if (!cloud.ListFiles(folderId, files))
    {
        return false;
    }
    for (const Json &file : files)
    {
        const std::string name = SaveName(file["title"].Str());
        if (name.empty())
        {
            continue;
        }
        // Drive gives the size as text, as JSON numbers lose large ones.
        const std::optional<unsigned long long> size =
            ParseNumber<unsigned long long>(file["fileSize"].Str());
        if (!size)
        {
            debugPrintf("ListCloudSaves: %s has no size\n", name.c_str());
        }
        const CloudSave save{file["id"].Str(),
                             file["md5Checksum"].Str(),
                             ReadDescription(file["description"].Str()),
                             size.value_or(0),
                             file["modifiedDate"].Str(),
                             IsMarkedCloudOnly(file)};
        const auto known = saves.find(name);
        if (known == saves.end())
        {
            saves.insert(std::make_pair(name, save));
            continue;
        }
        debugPrintf("ListCloudSaves: %s is in the cloud twice\n", name.c_str());
        const SaveBase *base = state.Find(name);
        const bool baseNamesThis = base != nullptr && base->fileId == save.fileId;
        const bool baseNamesKnown = base != nullptr && base->fileId == known->second.fileId;
        if (baseNamesThis || (!baseNamesKnown && save.fileId < known->second.fileId))
        {
            known->second = save;
        }
    }
    return true;
}
