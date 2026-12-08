// SPDX-License-Identifier: GPL-3.0-or-later
// The VSH plugins' code as traced: before the launcher or the save menu calls a function of
// explore_plugin's or xmb_plugin's, or relies on a word of their code, it checks the function's
// instruction words against the traced firmware (4.82/4.88). A word relocated as the plugin was
// loaded is checked by its opcode and registers alone.

#ifndef CSU_TRACED_CODE_H
#define CSU_TRACED_CODE_H

#include <stddef.h>
#include <stdint.h>

// An instruction word's bits that must match: all, or the opcode and registers of a relocated
// immediate.
#define TRACED_WHOLE 0xffffffffu
#define TRACED_IMMEDIATE 0xffff0000u

// PowerPC instructions as traced, their immediate 0: "lis rA" and the "lwz" or "stw" that loads
// from or stores to the address it builds, with their registers.
#define LIS_R9 0x3d200000u
#define LIS_R30 0x3fc00000u
#define LWZ_R0_R9 0x80090000u
#define LWZ_R3_R9 0x80690000u
#define LWZ_R3_R30 0x807e0000u
#define LWZ_R9_R9 0x81290000u
#define LWZ_R11_R9 0x81690000u
#define STW_R5_R9 0x90a90000u
#define STW_R29_R9 0x93a90000u

/** An instruction of a function as traced: its distance from the function's start in bytes. */
typedef struct
{
    uint32_t offset;
    uint32_t word;
    uint32_t mask;
} traced_word;

/** A function descriptor, as PPU function pointers point to: code address and TOC. */
typedef struct
{
    uint32_t code;
    uint32_t toc;
} function_descriptor;

/**
 * Whether a function's code is as traced: each word, by its mask.
 * @param count the words' count
 */
int traced_code_matches(const uint32_t *function, const traced_word *words, size_t count);

/**
 * The address an "lis rA, high" and a later "lwz" or "stw" with "low(rA)" in a function load from
 * or store to, as the plugin's loader patched the two halves.
 * @param lis_at the lis's distance from the function's start, in bytes; access_at the other's
 * @param lis_opcode the lis with its register, its low half 0; access_opcode the other's
 * @return 0 when either word is not the instruction expected
 */
uint32_t traced_loaded_address(const uint32_t *function, uint32_t lis_at, uint32_t lis_opcode,
                               uint32_t access_at, uint32_t access_opcode);

#endif
