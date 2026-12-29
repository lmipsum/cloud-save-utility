// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/Notice.h"

namespace
{
const char kAppName[] = "Cloud Save Utility: ";

/** Whether a character is a capital ASCII letter. */
bool IsUpper(char c)
{
    return c >= 'A' && c <= 'Z';
}

/** Whether a character is a small ASCII letter. */
bool IsLower(char c)
{
    return c >= 'a' && c <= 'z';
}
} // namespace

Notice Result(const std::string &text)
{
    return Notice{text, false};
}

Notice Problem(const std::string &text)
{
    return Notice{text, true};
}

std::string NotificationLine(const Notice &notice)
{
    std::string line = notice.text;
    // After the app's name the sentence goes on: "Sync completed." is "sync completed.", while a
    // word in capitals, such as "PS3", keeps them.
    if (line.size() > 1 && IsUpper(line[0]) && IsLower(line[1]))
    {
        line[0] = static_cast<char>(line[0] - 'A' + 'a');
    }
    for (char &c : line)
    {
        if (c == '\n' || c == '\r')
        {
            c = ' ';
        }
    }
    return kAppName + line;
}
