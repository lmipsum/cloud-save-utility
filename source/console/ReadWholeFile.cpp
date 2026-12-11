// SPDX-License-Identifier: GPL-3.0-or-later
#include "console/ReadWholeFile.h"

#include <fstream>

bool ReadWholeFile(const std::string &path, std::string &text)
{
    std::ifstream file(path.c_str(), std::ios::binary | std::ios::ate);
    if (!file)
    {
        return false;
    }
    // Sized at once and read in place: an upload's file may be megabytes.
    const std::streamoff size = file.tellg();
    if (size < 0 || !file.seekg(0))
    {
        return false;
    }
    text.resize(static_cast<std::size_t>(size));
    return size == 0 || file.read(&text[0], size);
}
