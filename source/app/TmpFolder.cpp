// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/TmpFolder.h"

#include "csu_paths.h"

bool MakeTmpFolder(LocalStorage &storage)
{
    storage.MakeDirectory(CSU_TMP_ROOT);
    return FileExists(storage, CSU_TMP_ROOT);
}

bool RemoveTmpFolder(LocalStorage &storage)
{
    RemoveTree(storage, CSU_TMP_ROOT);
    return !FileExists(storage, CSU_TMP_ROOT);
}
