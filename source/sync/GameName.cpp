// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/GameName.h"

#include "text/Utf8.h"

#include <algorithm>
#include <cctype>
#include <cstddef>

namespace
{
const std::size_t kTitleIdLength = 9;
// The longest title a PARAM.SFO holds: its TITLE is at most 128 bytes, the closing NUL among them
// (https://www.psdevwiki.com/ps3/PARAM.SFO). The system dialog refuses a text that is too long.
const std::size_t kMaxTitleLength = 127;

/** The text without spaces at either end. */
std::string Trim(const std::string &text)
{
    const std::size_t first = text.find_first_not_of(' ');
    return first == std::string::npos ? std::string()
                                      : text.substr(first, text.find_last_not_of(' ') - first + 1);
}

/** A title without control characters or spaces around it, no longer than a PARAM.SFO's. */
std::string ShownTitle(const std::string &title)
{
    std::string shown;
    for (const char c : title)
    {
        if (static_cast<unsigned char>(c) >= ' ' && c != '\x7f')
        {
            shown += c;
        }
    }
    // Some games start their titles with spaces, which would put them first in a sorted list.
    return Trim(CutText(Trim(shown), kMaxTitleLength));
}
} // namespace

std::string TitleId(const std::string &save)
{
    return save.substr(0, kTitleIdLength);
}

std::string GameName(const std::string &titleId, const std::string &title)
{
    const std::string shown = ShownTitle(title);
    return shown.empty() ? titleId : shown;
}

std::string GameLabel(const std::string &titleId, const std::string &title)
{
    const std::string shown = ShownTitle(title);
    return shown.empty() ? titleId : shown + " (" + titleId + ")";
}

std::string CutText(const std::string &text, std::size_t bytes)
{
    if (text.size() <= bytes)
    {
        return text;
    }
    // The cut goes before the character that the first byte left out belongs to.
    return text.substr(0, CharacterStart(text, bytes));
}

bool LessIgnoringCase(const std::string &a, const std::string &b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](char x, char y)
                                        {
                                            return std::tolower(static_cast<unsigned char>(x)) <
                                                   std::tolower(static_cast<unsigned char>(y));
                                        });
}
