// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH's vshtask library, as the launcher imports it by NID (its stubs/ exports.yml).
 */

#ifndef CSU_VSHTASK_H
#define CSU_VSHTASK_H

/**
 * vshtask's notification, which shows a line of UTF-8 in the XMB's corner.
 * @param arg 0, as the launcher passes it; its meaning is not known
 * @param message the line, NUL-ended
 */
int vshtask_notify(int arg, const char *message);

#endif
