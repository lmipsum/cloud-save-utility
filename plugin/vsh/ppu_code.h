// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The PPU's code as the plugins read it in the VSH's modules: the instruction words they look for
 * and the function descriptor a PPU function pointer points to (PowerPC 64-bit ELF ABI, 32-bit
 * addresses on the PS3).
 */

#ifndef CSU_PPU_CODE_H
#define CSU_PPU_CODE_H

#include <stdint.h>

/**
 * @name PowerPC instructions with their immediate 0
 * "lis rA" and the "lwz" or "stw" that loads from or stores to the address the lis builds, with
 * their registers. The VSH's loader fills in the immediates when it relocates a module, so only
 * the opcode and registers are known ahead (firmware_code_check_loaded_address reads the rest).
 * @{
 */
#define LIS_R9 0x3d200000u
#define LIS_R30 0x3fc00000u
#define LWZ_R0_R9 0x80090000u
#define LWZ_R3_R9 0x80690000u
#define LWZ_R3_R30 0x807e0000u
#define LWZ_R9_R9 0x81290000u
#define LWZ_R11_R9 0x81690000u
#define STW_R5_R9 0x90a90000u
#define STW_R29_R9 0x93a90000u
/** @} */

/** A function descriptor, which a PPU function pointer points to. */
typedef struct
{
    uint32_t code; ///< The address of the function's first instruction.
    uint32_t toc;  ///< The address of its table of contents, which r2 holds while it runs.
} function_descriptor;

#endif
