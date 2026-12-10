// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb/XmbWrite.h"

#include "log/DebugLog.h"
#include "xmb/XmbScripts.h"

#include <algorithm>

namespace
{
/** Creates each folder of a path that ends in a slash, as the game data lacks them before the
 * first lists. */
void MakeDirectories(LocalStorage &storage, const std::string &path)
{
    for (std::size_t slash = path.find('/', 1); slash != std::string::npos;
         slash = path.find('/', slash + 1))
    {
        storage.MakeDirectory(path.substr(0, slash));
    }
}
} // namespace

bool WriteXmbLists(LocalStorage &storage, const XmbPlace &place, const XmbLists &lists)
{
    MakeDirectories(storage, place.directory);
    bool written = true;
    for (const XmbFile &file : lists.files)
    {
        written = written && storage.Write(place.directory + file.name, file.content);
    }
    for (const std::string &old : StaleXmbFiles(storage.List(place.directory), lists))
    {
        storage.Remove(place.directory + old);
    }
    if (!written)
    {
        debugPrintf("WriteXmbLists: the lists cannot be written\n");
    }
    return written;
}

bool WriteUserXmbLists(UserSave &save, const XmbLists &lists)
{
    for (const XmbFile &file : lists.files)
    {
        save.Write(file.name, file.content, SaveFileKind::Plain);
    }
    for (const std::string &old : StaleXmbFiles(save.Names(), lists))
    {
        save.Remove(old);
    }
    return save.Commit();
}

bool RemoveUserXmbLists(UserSave &save)
{
    for (const std::string &name : save.Names())
    {
        if (IsXmbListFile(name))
        {
            save.Remove(name);
        }
    }
    return save.Commit();
}

bool WriteXmbScripts(LocalStorage &storage, const XmbPlace &place)
{
    MakeDirectories(storage, place.scriptDirectory);
    const std::vector<XmbScript> scripts = XmbScripts();
    bool written = true;
    for (const XmbScript &script : scripts)
    {
        written = written && storage.Write(place.scriptDirectory + script.key + xmbScriptSuffix,
                                           XmbScriptText(place, script));
    }
    for (const std::string &name : storage.List(place.scriptDirectory))
    {
        const bool used =
            std::any_of(scripts.begin(), scripts.end(), [&name](const XmbScript &script)
                        { return script.key + xmbScriptSuffix == name; });
        if (!used)
        {
            storage.Remove(place.scriptDirectory + name);
        }
    }
    if (!written)
    {
        debugPrintf("WriteXmbScripts: the scripts cannot be written\n");
    }
    return written;
}

bool WriteXmbFolder(LocalStorage &storage, const XmbPlace &place, const std::string &listsDirectory)
{
    MakeDirectories(storage, place.sharedDirectory);
    const bool written =
        storage.Write(place.sharedDirectory + xmbFolderFile, XmbFolderFile(place, listsDirectory));
    if (!written)
    {
        debugPrintf("WriteXmbFolder: the folder's list cannot be written\n");
    }
    return written;
}
