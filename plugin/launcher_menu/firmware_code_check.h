// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH plugins' code as traced: before the launcher or the save menu calls a function of
 * explore_plugin's or xmb_plugin's, or relies on a word of their code, it checks the function's
 * instruction words against the traced firmware (4.82/4.88). A word relocated as its module was
 * loaded is checked by its opcode and registers alone.
 */

#ifndef CSU_FIRMWARE_CODE_CHECK_H
#define CSU_FIRMWARE_CODE_CHECK_H

#include <stddef.h>
#include <stdint.h>

/**
 * @name Masks of an instruction word's bits that must match
 * FIRMWARE_CODE_CHECK_WHOLE checks every bit. FIRMWARE_CODE_CHECK_IMMEDIATE checks only the
 * opcode and registers of an instruction whose immediate the VSH's loader relocates.
 * @{
 */
#define FIRMWARE_CODE_CHECK_WHOLE 0xffffffffu
#define FIRMWARE_CODE_CHECK_IMMEDIATE 0xffff0000u
/** @} */

/** An instruction word of a function, as traced in the firmware. */
typedef struct
{
    uint32_t offset; ///< The word's distance from the function's start, in bytes.
    uint32_t word;   ///< The traced word, its unchecked bits 0.
    uint32_t mask;   ///< The bits that must match (FIRMWARE_CODE_CHECK_WHOLE or _IMMEDIATE).
} firmware_code_check_word;

/**
 * Whether a function's code is as traced: each word, by its mask.
 * @param function the function's first instruction, at its run-time address
 * @param words the words to check
 * @param count the number of words
 * @return 1 when every word matches, else 0
 */
int firmware_code_check_matches(const uint32_t *function, const firmware_code_check_word *words,
                                size_t count);

/**
 * The address an "lis rA, high" and a later "lwz" or "stw" with "low(rA)" in a function load from
 * or store to, as the VSH's loader relocated the two halves when it loaded the function's module.
 * @param function the function's first instruction, at its run-time address
 * @param lis_at the lis's distance from the function's start, in bytes
 * @param lis_opcode the lis with its register and an immediate of 0 (LIS_R9, ppu_code.h)
 * @param access_at the lwz's or stw's distance from the function's start, in bytes
 * @param access_opcode the lwz or stw with its registers and an immediate of 0 (ppu_code.h)
 * @return the run-time address, or 0 when either word is not the instruction expected
 */
uint32_t firmware_code_check_loaded_address(const uint32_t *function, uint32_t lis_at,
                                            uint32_t lis_opcode, uint32_t access_at,
                                            uint32_t access_opcode);

#endif
