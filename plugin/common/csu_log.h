// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The plugin modules' log, a line each call, in CSU_LOG_FILE (csu_plugin_paths.h). Only a build
 * with CSU_PLUGIN_LOG writes it; otherwise the calls compile to nothing, and a release writes no
 * file. Each call opens, appends to and closes the file, so it keeps no state between calls; a
 * text longer than a line's room is cut.
 */

#ifndef CSU_LOG_H
#define CSU_LOG_H

#include <stdint.h>

#if CSU_PLUGIN_LOG
/** Appends a line to the log. */
void csu_log(const char *text);
/** Appends a line to the log: the text, then the value in hex. */
void csu_log_value(const char *text, uint32_t value);
#else
static inline void csu_log(const char *text)
{
    (void)text;
}
static inline void csu_log_value(const char *text, uint32_t value)
{
    (void)text;
    (void)value;
}
#endif

#endif
