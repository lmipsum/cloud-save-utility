// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Stands in for plugin/vsh/vsh_types.h, whose VSH types only the console's 32-bit pointers
 * fit: the tested code takes only the VSH's allocator from it (Fakes.h).
 */

#ifndef CSU_VSH_TYPES_H
#define CSU_VSH_TYPES_H

void *vsh_new(unsigned int size);
void vsh_delete(void *block);

#endif
