// SPDX-License-Identifier: GPL-3.0-or-later
// The plugin modules' log, a line each call, in CSU_LOG_FILE. Only a build with CSU_PLUGIN_LOG
// writes it; otherwise the calls compile to nothing, and a release writes no file.

#ifndef CSU_LOG_H
#define CSU_LOG_H

#include <stdint.h>

#define CSU_LOG_FILE "/dev_hdd0/tmp/csu_menu.log"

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
