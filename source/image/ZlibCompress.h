// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

/** Compresses bytes into a zlib stream with zlib itself, as tightly as it can; empty on failure. */
std::string ZlibCompress(const std::string &bytes);
