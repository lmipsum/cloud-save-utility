// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "ui/CloudSaveText.h"

#include <string>

TEST(FreeSpaceReadsInNumbersAloneAsTheSystemsOnlineStorage)
{
    const unsigned long long gigabyte = 1024ULL * 1024 * 1024;
    CHECK_EQUAL(std::string("11.8 GB / 15 GB"), ShownFreeSpace(gigabyte * 32 / 10, 15 * gigabyte));
    CHECK_EQUAL(std::string("850 MB / 1 GB"),
                ShownFreeSpace(gigabyte - 850ULL * 1024 * 1024, gigabyte));
    CHECK_EQUAL(std::string("2047 GB / 2048 GB"), ShownFreeSpace(gigabyte, 2048 * gigabyte));
    // Over its limit: nothing free.
    CHECK_EQUAL(std::string("0 MB / 15 GB"), ShownFreeSpace(16 * gigabyte, 15 * gigabyte));
    // A storage without a limit has no free space to tell.
    CHECK(ShownFreeSpace(gigabyte * 75 / 10, 0).empty());
}

TEST(AccountShowsItsNameAndItsAddressWithTheLocalPartHidden)
{
    const std::string dots = "•••";
    CHECK_EQUAL("j" + dots + "e@example.com", MaskedEmail("jane.doe@example.com"));
    CHECK_EQUAL("a" + dots + "c@x.hu", MaskedEmail("abc@x.hu"));
    // One or two letters keep their first alone, so that none is left whole.
    CHECK_EQUAL("a" + dots + "@x.hu", MaskedEmail("ab@x.hu"));
    CHECK_EQUAL("a" + dots + "@x.hu", MaskedEmail("a@x.hu"));
    // A letter of more than one byte is kept whole; the domain is never hidden.
    CHECK_EQUAL("é" + dots + "ü@sub.example.com", MaskedEmail("éva.mü@sub.example.com"));
    CHECK(MaskedEmail("").empty());
    CHECK_EQUAL("Name Surname (j" + dots + "e@example.com)",
                ShownAccount("Name Surname", "j.doe@example.com"));
    // Without a name, the masked address alone; without an address, the name alone.
    CHECK_EQUAL("j" + dots + "e@example.com", ShownAccount("", "j.doe@example.com"));
    CHECK_EQUAL(std::string("Name"), ShownAccount("Name", ""));
    CHECK(ShownAccount("", "").empty());
}

TEST(SizesAndTimesReadAsAPersonReadsThem)
{
    CHECK_EQUAL(std::string("3787 KB"), SizeText(3878400));
    CHECK_EQUAL(std::string("9999 KB"), SizeText(9999 * 1024 + 1023));
    CHECK_EQUAL(std::string("36 MB"), SizeText(38 * 1000 * 1000));
    // The console's own: day first, 12-hour clock, an hour east of UTC.
    const DateStyle console{DateOrder::DayMonthYear, true, 60};
    CHECK_EQUAL(std::string("14/11/2026  11:56 AM"),
                ShownTime("2026-11-14T10:56:21.672Z", console));
    CHECK_EQUAL(std::string("29/12/2023  6:19 PM"), ShownTime("2023-12-29T17:19:00.000Z", console));
    // Midnight and noon, and a date that local time moves to the next day, month and year.
    CHECK_EQUAL(std::string("1/1/2024  12:30 AM"), ShownTime("2023-12-31T23:30:00.000Z", console));
    CHECK_EQUAL(std::string("14/11/2026  12:05 PM"),
                ShownTime("2026-11-14T11:05:00.000Z", console));
    CHECK_EQUAL(
        std::string("2024/2/29  12:05"),
        ShownTime("2024-02-29T13:05:00.000Z", DateStyle{DateOrder::YearMonthDay, false, -60}));
    CHECK_EQUAL(
        std::string("12/31/2023  23:30"),
        ShownTime("2023-12-31T23:30:00.000Z", DateStyle{DateOrder::MonthDayYear, false, 0}));
    // A time not in Drive's form, or out of range, is shown as it is.
    CHECK_EQUAL(std::string("soon"), ShownTime("soon", console));
    CHECK_EQUAL(std::string("2026-13-45T99:99"), ShownTime("2026-13-45T99:99", console));
}

TEST(TimeOnADayTheMonthHasNotIsShownAsItIs)
{
    const DateStyle style{DateOrder::YearMonthDay, false, 0};
    CHECK_EQUAL(std::string("2026-02-31T10:00"), ShownTime("2026-02-31T10:00", style));
    CHECK_EQUAL(std::string("2026-04-31T10:00"), ShownTime("2026-04-31T10:00", style));
    CHECK_EQUAL(std::string("2023-02-29T10:00"), ShownTime("2023-02-29T10:00", style));
    CHECK_EQUAL(std::string("2024/2/29  10:00"), ShownTime("2024-02-29T10:00", style));
    // A field with a sign is not in Drive's form either.
    CHECK_EQUAL(std::string("2026-+1-01T10:00"), ShownTime("2026-+1-01T10:00", style));
}

TEST(TimeOfAnyFourDigitYearIsShown)
{
    const DateStyle style{DateOrder::YearMonthDay, false, 60};
    CHECK_EQUAL(std::string("10000/1/1  0:30"), ShownTime("9999-12-31T23:30:00.000Z", style));
    CHECK_EQUAL(
        std::string("1969/12/31  23:30"),
        ShownTime("1970-01-01T00:30:00.000Z", DateStyle{DateOrder::YearMonthDay, false, -60}));
}
