// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/SaveBrowser.h"
#include "ui/Notice.h"

#include <cstddef>
#include <string>
#include <vector>

/** The order of a date's parts, as the console's settings choose it. */
enum class DateOrder
{
    YearMonthDay,
    DayMonthYear,
    MonthDayYear
};

/** How the console shows dates and times. */
struct DateStyle
{
    DateOrder order;
    /** True for a 12-hour clock with AM and PM, false for a 24-hour one. */
    bool clock12;
    /** The console's local time minus UTC, in minutes, summer time included. */
    int offsetMinutes;
};

/** A size the way the console shows a save's: "3787 KB", or "36 MB" from 10000 KB on. */
std::string SizeText(unsigned long long bytes);

/**
 * The Google storage's free space and size, in numbers alone, as the Saved Data Utility's Online
 * Storage row and its Information show its own ("Free Space").
 * @param used the bytes in use
 * @param total the storage's size; 0 when it has no limit
 * @return such as "11.8 GB / 15 GB", or "850 MB / 15 GB"; empty without a limit, as no free
 *         space is known then
 */
std::string ShownFreeSpace(unsigned long long used, unsigned long long total);

/**
 * An address with its local part hidden but its first and last letters, as the Google account
 * line shows it: "m•••l@gmail.com"; a local part of one or two letters keeps its first alone,
 * "m•••@gmail.com". The domain stays whole.
 * @param address the account's address, UTF-8
 * @return empty for an empty address
 */
std::string MaskedEmail(const std::string &address);

/**
 * The signed-in Google account as the app's folder row shows it under its title.
 * @param displayName the account's name; may be empty
 * @param address the account's address, masked as MaskedEmail() does; may be empty
 * @return the name and the masked address, "Name (m•••l@gmail.com)"; the masked address alone
 *         without a name; the name alone without an address
 */
std::string ShownAccount(const std::string &displayName, const std::string &address);

/**
 * Drive's time of a change in local time, the way the console shows dates.
 * @param modified UTC, such as "2026-11-14T10:56:21.672Z"
 * @param style the console's date and time settings
 * @return such as "28/2/2024  11:33 PM", as the console writes it: no leading zeros, two spaces
 * before the time; the time as it is when it is not in Drive's form
 */
std::string ShownTime(const std::string &modified, const DateStyle &style);

/** A number of saves, such as "1 save" or "3 saves". */
std::string SaveCount(std::size_t count);

/** A save's detail as it is shown: games often end it with line breaks, which only take room. */
std::string ShownDetail(const std::string &detail);

/**
 * A text short enough for the system dialog, which takes fewer than 512 bytes.
 * @param head the text's start, kept whole
 * @param middle the part that gives way, cut where a UTF-8 character starts
 * @param tail the text's end, kept whole
 * @return head, middle and tail together
 */
std::string FitInDialog(const std::string &head, const std::string &middle,
                        const std::string &tail);

/**
 * Why saves were not deleted from the cloud: the console has them, so the next sync would only
 * upload them again. The reason is said once, then the saves a line each, as many as a dialog
 * has room for and a count of the rest.
 * @param head what is said first, such as the count of those deleted; empty for nothing
 * @param names the saves kept, at least one
 */
std::string KeptOnConsoleText(const std::string &head, const std::vector<std::string> &names);
