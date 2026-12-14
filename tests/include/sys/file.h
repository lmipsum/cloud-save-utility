// SPDX-License-Identifier: GPL-3.0-or-later
// Stands in for PSL1GHT's <sys/file.h> when the app's code is built for the tests on a PC: it
// offers the console file calls that code makes, done with the PC's own.
#pragma once

#include <sys/stat.h>

/** A file's status; the PC's has the st_size the app reads of the console's. */
typedef struct stat sysFSStat;

inline int sysFsChmod(const char *path, int mode)
{
    return chmod(path, static_cast<mode_t>(mode));
}

inline int sysFsStat(const char *path, sysFSStat *status)
{
    return stat(path, status);
}
