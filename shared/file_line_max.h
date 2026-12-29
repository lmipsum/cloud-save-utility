// SPDX-License-Identifier: GPL-3.0-or-later
// The longest line the plugins read of the app's text files (plugin/launcher_menu/file_lines.h),
// which the app's lines are made to fit. C and C++ include it alike.

#ifndef CSU_FILE_LINE_MAX_H
#define CSU_FILE_LINE_MAX_H

/** The longest line, in bytes with its NUL; XmbLists.cpp asserts that the app's lines fit. */
#define FILE_LINE_MAX_BYTES 4096

#endif
