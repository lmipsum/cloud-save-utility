// SPDX-License-Identifier: GPL-3.0-or-later
#include "db_row_time.h"

#include "big_endian.h"

/** The year the stored years count from. */
#define YEARS_FROM 1900
/** The last year a stored time may have. */
#define LAST_YEAR 9999

/** The signed big-endian word at an index of the bytes. */
static int32_t word_at(const uint8_t *bytes, int index)
{
    return (int32_t)big_endian_word(bytes + 4 * index);
}

int db_row_time_read(const uint8_t *bytes, db_row_time *time)
{
    time->second = word_at(bytes, 0);
    time->minute = word_at(bytes, 1);
    time->hour = word_at(bytes, 2);
    time->day = word_at(bytes, 3);
    time->month = word_at(bytes, 4) + 1;
    time->year = word_at(bytes, 5) + YEARS_FROM;
    return time->year >= 0 && time->year <= LAST_YEAR && time->month >= 1 && time->month <= 12 &&
           time->day >= 1 && time->day <= 31 && time->hour >= 0 && time->hour <= 23 &&
           time->minute >= 0 && time->minute <= 59 && time->second >= 0 && time->second <= 59;
}
