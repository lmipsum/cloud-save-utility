// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The system's sysPrxForUser library (liblv2.sprx, in every process, the VSH's too), as the
 * plugin modules import it through PS3DK's liblv2_stub (-llv2), which exports these names: its C
 * string and memory functions, which the modules call where they link no C library. webMAN-MOD's
 * vsh/sys_prx_for_user.h declares the same functions by their NIDs. The PC's tests map them to
 * the C library's (tests/plugin).
 */

#ifndef CSU_SYS_PRX_FOR_USER_H
#define CSU_SYS_PRX_FOR_USER_H

#include <stddef.h>

/** strlen's. */
size_t _sys_strlen(const char *text);

/** strcmp's: below 0, 0 or above 0. */
int _sys_strcmp(const char *a, const char *b);

/** strncmp's: the first bytes, at most count of them, up to a NUL. */
int _sys_strncmp(const char *a, const char *b, size_t count);

/** memcmp's. */
int _sys_memcmp(const void *a, const void *b, size_t count);

/** memcpy's: the areas do not overlap. */
void *_sys_memcpy(void *to, const void *from, size_t count);

/** memset's. */
void *_sys_memset(void *to, int value, size_t count);

/** qsort's. The order is called on the caller's thread, with no context: its elements carry it. */
void _sys_qsort(void *elements, size_t count, size_t size,
                int (*order)(const void *a, const void *b));

#endif
