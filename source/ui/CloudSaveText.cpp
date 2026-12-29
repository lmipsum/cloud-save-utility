// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/CloudSaveText.h"

#include "sync/GameName.h"
#include "text/ParseNumber.h"
#include "text/Utf8.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iomanip>
#include <optional>
#include <sstream>

namespace
{
const unsigned long long kBytesPerKilobyte = 1024;
// From this many kilobytes on, the console counts a save's size in megabytes; the line and the
// rounding down are read from two sizes the console showed, not from a documented rule.
const unsigned long long kKilobytesShownUpTo = 10000;
// Drive's "YYYY-MM-DDTHH:MM", then seconds and the zone: where each field starts, and its length.
const std::size_t kYearAt = 0;
const std::size_t kYearLength = 4;
const std::size_t kMonthAt = 5;
const std::size_t kDayAt = 8;
const std::size_t kHourAt = 11;
const std::size_t kMinuteAt = 14;
const std::size_t kFieldLength = 2;
// The system dialog takes a text of fewer than 512 bytes.
const std::size_t kDialogTextBytes = 511;
const std::size_t kShortestTime = kMinuteAt + kFieldLength;
const unsigned kFirstYear = 1970;
// Any year of four digits: std::chrono counts the minutes in 64 bits.
const unsigned kLastYear = 9999;
// What the console puts between a save's date and its time.
const char kDateTimeSeparator[] = "  ";
const unsigned long long kBytesPerMegabyte = 1024 * 1024;
const unsigned long long kBytesPerGigabyte = 1024 * kBytesPerMegabyte;
// What stands for the hidden letters of an address: U+2022, which the XMB's fonts have.
const char kHiddenLetters[] = "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2";

/**
 * A field of a time in Drive's form.
 * @param time the time
 * @param at where the field starts
 * @param length its digits
 * @param lowest the lowest value it may have
 * @param highest the highest value it may have
 * @return nothing when the field is not all digits or out of range
 */
std::optional<unsigned> ReadField(const std::string &time, std::size_t at, std::size_t length,
                                  unsigned lowest, unsigned highest)
{
    const std::optional<unsigned> number =
        ParseNumber<unsigned>(std::string_view(time).substr(at, length));
    if (!number || *number < lowest || *number > highest)
    {
        return std::nullopt;
    }
    return number;
}

/** A storage size: whole megabytes below a gigabyte, gigabytes to one decimal from there on. */
std::string StorageSizeText(unsigned long long bytes)
{
    std::ostringstream text;
    if (bytes < kBytesPerGigabyte)
    {
        text << (bytes + kBytesPerMegabyte / 2) / kBytesPerMegabyte << " MB";
        return text.str();
    }
    const unsigned long long tenths = (bytes * 10 + kBytesPerGigabyte / 2) / kBytesPerGigabyte;
    text << tenths / 10;
    if (tenths % 10 != 0)
    {
        text << '.' << tenths % 10;
    }
    text << " GB";
    return text.str();
}
} // namespace

std::string SizeText(unsigned long long bytes)
{
    const unsigned long long kilobytes = bytes / kBytesPerKilobyte;
    std::ostringstream text;
    if (kilobytes < kKilobytesShownUpTo)
    {
        text << kilobytes << " KB";
    }
    else
    {
        text << kilobytes / kBytesPerKilobyte << " MB";
    }
    return text.str();
}

std::string ShownFreeSpace(unsigned long long used, unsigned long long total)
{
    if (total == 0)
    {
        return std::string();
    }
    return StorageSizeText(used < total ? total - used : 0) + " / " + StorageSizeText(total);
}

std::string MaskedEmail(const std::string &address)
{
    if (address.empty())
    {
        return std::string();
    }
    const std::size_t at = address.rfind('@');
    const std::size_t localEnd = at == std::string::npos ? address.size() : at;
    const std::size_t firstEnd = NextCharacter(address, 0);
    std::string masked = address.substr(0, std::min(firstEnd, localEnd)) + kHiddenLetters;
    const std::size_t lastStart = PreviousCharacter(address, localEnd);
    // Two letters or fewer keep their first alone, so that none is left whole.
    if (localEnd > 0 && lastStart >= firstEnd && NextCharacter(address, firstEnd) < localEnd)
    {
        masked += address.substr(lastStart, localEnd - lastStart);
    }
    return masked + address.substr(localEnd);
}

std::string ShownAccount(const std::string &displayName, const std::string &address)
{
    const std::string masked = MaskedEmail(address);
    if (displayName.empty() || masked.empty())
    {
        return displayName.empty() ? masked : displayName;
    }
    return displayName + " (" + masked + ")";
}

std::string ShownTime(const std::string &modified, const DateStyle &style)
{
    if (modified.size() < kShortestTime || modified[kMonthAt - 1] != '-' ||
        modified[kDayAt - 1] != '-' || modified[kHourAt - 1] != 'T' ||
        modified[kMinuteAt - 1] != ':')
    {
        return modified;
    }
    const std::optional<unsigned> year =
        ReadField(modified, kYearAt, kYearLength, kFirstYear, kLastYear);
    const std::optional<unsigned> month = ReadField(modified, kMonthAt, kFieldLength, 1, 12);
    const std::optional<unsigned> day = ReadField(modified, kDayAt, kFieldLength, 1, 31);
    const std::optional<unsigned> hour = ReadField(modified, kHourAt, kFieldLength, 0, 23);
    const std::optional<unsigned> minute = ReadField(modified, kMinuteAt, kFieldLength, 0, 59);
    if (!year || !month || !day || !hour || !minute)
    {
        return modified;
    }
    const std::chrono::year_month_day date{std::chrono::year(static_cast<int>(*year)),
                                           std::chrono::month(*month), std::chrono::day(*day)};
    // Such as 31 April, or 29 February of a common year.
    if (!date.ok())
    {
        return modified;
    }
    const std::chrono::sys_time<std::chrono::minutes> local =
        std::chrono::sys_days(date) + std::chrono::hours(*hour) + std::chrono::minutes(*minute) +
        std::chrono::minutes(style.offsetMinutes);
    // Floored, so a time before 1970 still lands on the right day.
    const std::chrono::sys_days midnight = std::chrono::floor<std::chrono::days>(local);
    const std::chrono::year_month_day localDate(midnight);
    const int localYear = static_cast<int>(localDate.year());
    const unsigned localMonth = static_cast<unsigned>(localDate.month());
    const unsigned localDay = static_cast<unsigned>(localDate.day());

    std::ostringstream text;
    text << std::setfill('0');
    switch (style.order)
    {
    case DateOrder::YearMonthDay:
        text << localYear << '/' << localMonth << '/' << localDay;
        break;
    case DateOrder::DayMonthYear:
        text << localDay << '/' << localMonth << '/' << localYear;
        break;
    case DateOrder::MonthDayYear:
        text << localMonth << '/' << localDay << '/' << localYear;
        break;
    }
    const std::chrono::hh_mm_ss<std::chrono::minutes> clock(local - midnight);
    const long localMinute = clock.minutes().count();
    if (style.clock12)
    {
        text << kDateTimeSeparator << std::chrono::make12(clock.hours()).count() << ':'
             << std::setw(2) << localMinute << (std::chrono::is_am(clock.hours()) ? " AM" : " PM");
    }
    else
    {
        text << kDateTimeSeparator << clock.hours().count() << ':' << std::setw(2) << localMinute;
    }
    return text.str();
}

std::string SaveCount(std::size_t count)
{
    std::ostringstream text;
    text << count << (count == 1 ? " save" : " saves");
    return text.str();
}

std::string ShownDetail(const std::string &detail)
{
    // Without any other character npos + 1 wraps to 0, which leaves nothing.
    return detail.substr(0, detail.find_last_not_of('\n') + 1);
}

std::string FitInDialog(const std::string &head, const std::string &middle, const std::string &tail)
{
    const std::size_t used = head.size() + tail.size();
    return head + CutText(middle, used < kDialogTextBytes ? kDialogTextBytes - used : 0) + tail;
}

std::string KeptOnConsoleText(const std::string &head, const std::vector<std::string> &names)
{
    const bool one = names.size() == 1;
    std::string text = (head.empty() ? head : head + "\n") +
                       (one ? "This PS3 has this save, so it stays in the cloud; delete it on this "
                              "PS3 first, or the next sync uploads it again:"
                            : "This PS3 has these saves, so they stay in the cloud; delete them "
                              "on this PS3 first, or the next sync uploads them again:");
    for (std::size_t shown = 0; shown < names.size(); ++shown)
    {
        const std::size_t left = names.size() - shown;
        const std::string line = "\n" + names[shown];
        // Room is kept for the line that counts the rest, unless this is the last name.
        const std::string rest = "\n...and " + std::to_string(left - 1) + " more.";
        if (text.size() + line.size() + (left > 1 ? rest.size() : 0) > kDialogTextBytes)
        {
            return text + "\n...and " + std::to_string(left) + " more.";
        }
        text += line;
    }
    return text;
}
