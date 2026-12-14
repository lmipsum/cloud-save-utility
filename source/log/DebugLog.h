// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Playstation 3 Cloud Drive
 * Copyright (C) 2013-2014 Mohammad Haseeb aka MHAQS
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 *
 */
// The network log is NZHawk's PSL1GHT Logger (DebugLog.cpp).
#pragma once

/**
 * Opens the log: a debug build (LOG_HOST) sends it over UDP to the PC; a release build logs
 * nothing.
 */
void debugInit();

/** Closes the log that debugInit() opened. */
void debugClose();

/**
 * Logs text formatted as printf() formats it; text longer than the log's 1 KB buffer is cut short.
 * @param format the printf() format, followed by its values
 */
void debugPrintf(const char *format, ...);
