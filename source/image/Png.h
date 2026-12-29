// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "image/Picture.h"

#include <functional>
#include <string>

/** Compresses bytes into a zlib stream (RFC 1950). */
using Compress = std::function<std::string(const std::string &)>;

/**
 * A PNG of a picture: 8-bit RGBA, its rows unfiltered.
 * @param compress makes the zlib stream of the rows; empty when it cannot
 * @return empty when the rows could not be compressed
 */
std::string EncodePng(const Picture &picture, const Compress &compress);
