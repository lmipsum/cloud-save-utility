// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

/** What came of something the app did, as the user is told it. */
struct Notice
{
    /** One short sentence of what happened; or, for a problem, what the user must know. */
    std::string text;
    /** Whether the user must not miss it, so a dialog shows it rather than a notification. */
    bool problem;
};

/** A notice of a result, which a notification shows once the app has gone. */
Notice Result(const std::string &text);

/**
 * A notice the user must not miss, which a dialog shows while the app is in front: something that
 * went wrong, or a word on saves that did not go as the user may think.
 */
Notice Problem(const std::string &text);

/**
 * The line the launcher plugin shows as a notification: the result after the app's name, so that
 * the user can tell which app it came from, on one line, as each line of the request is a
 * notification of its own. The result's first letter is made small, unless the word is in
 * capitals; a result is not to start with a name, such as "Google", which would lose its capital.
 */
std::string NotificationLine(const Notice &notice);
