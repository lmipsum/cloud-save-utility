// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH's memory by address, as the plugins read and write other plugins' objects and code:
 * volatile, as their owners change them meanwhile. The addresses are run-time ones: an ELF address
 * of a relocated module (explore_plugin, ps3_savedata_plugin) needs the module's load offset
 * added first; vsh.self is loaded where its ELF says.
 */

#ifndef CSU_VSH_MEMORY_H
#define CSU_VSH_MEMORY_H

#include <stdint.h>

/** A word of the VSH's memory, read as it is now. */
static inline uint32_t memory_word(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}

/** A byte of the VSH's memory, read as it is now. */
static inline uint8_t memory_byte(uint32_t address)
{
    return *(const volatile uint8_t *)(uintptr_t)address;
}

/** Writes a word of the VSH's memory. */
static inline void memory_set_word(uint32_t address, uint32_t value)
{
    *(volatile uint32_t *)(uintptr_t)address = value;
}

#endif
