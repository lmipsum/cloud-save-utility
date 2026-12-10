// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

/**
 * Whether a text ends with another.
 * @param text the text
 * @param end what it is to end with; an empty one ends every text
 */
inline bool EndsWith(const std::string &text, const std::string &end)
{
    return text.size() >= end.size() &&
           text.compare(text.size() - end.size(), end.size(), end) == 0;
}
