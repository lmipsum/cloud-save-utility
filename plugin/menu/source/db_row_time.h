// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * When a save was stored, as a row of the system's database has it (Ps3SaveData.timeModified):
 * big-endian words of the seconds, minutes, hours, the day, the month from 0 and the years from
 * 1900, in UTC (db_row_data.h).
 */

#ifndef CSU_DB_ROW_TIME_H
#define CSU_DB_ROW_TIME_H

#include <stdint.h>

/** A stored time's fields, the month from 1 and the whole year, as the console's time has them. */
typedef struct
{
    int32_t year;
    int32_t month;
    int32_t day;
    int32_t hour;
    int32_t minute;
    int32_t second;
} db_row_time;

/**
 * Reads a stored time from its 24 bytes.
 * @param bytes the time's 24 bytes
 * @param time receives the fields, also when they are out of range
 * @return 1 when valid; 0 when a field is out of its range, as ps3_savedata_plugin checks before
 *     it shows one, and the minute's too, which the console's time functions take as a 16-bit
 *     field
 */
int db_row_time_read(const uint8_t *bytes, db_row_time *time);

#endif
