// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

/**
 * The MD5 of file content, as the console and Drive give it: the app works out an archive's MD5
 * itself, so the test console and the test cloud must give the same.
 */
std::string ContentDigest(const std::string &content);
