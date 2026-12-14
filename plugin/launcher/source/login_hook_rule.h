// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What the login hook (login_hook.h) reads of the VSH before it hooks LoginXMB and as a login runs
 * through it: which traced firmware's LoginXMB is there, and whether its code is as traced. The
 * words are read through a reader, the VSH's memory on the console.
 */

#ifndef CSU_LOGIN_HOOK_RULE_H
#define CSU_LOGIN_HOOK_RULE_H

#include <stdint.h>

/**
 * Reads a word of the VSH's memory.
 * @param address the word's address
 * @return the word as it is now
 */
typedef uint32_t (*login_word_reader)(uint32_t address);

/** What tells the traced firmwares' LoginXMB apart. */
typedef struct
{
    /** The descriptor's TOC word: vsh.self's TOC of that firmware. */
    uint32_t toc;
    /**
     * The address of the flag of a login under way, in vsh.self's data (run-time = ELF address);
     * while the flag is set, LoginXMB returns at once.
     */
    uint32_t under_way;
} login_firmware;

/**
 * The traced firmware (4.82 or 4.88) whose LoginXMB is there, by its descriptor's TOC word.
 * @param read reads the VSH's memory
 * @return the firmware's entry; NULL for none of the traced
 */
const login_firmware *login_hook_firmware(login_word_reader read);

/**
 * Whether LoginXMB is as traced, so that the hook may take its descriptor: the firmware is a
 * traced one, the descriptor's code word is LoginXMB's code, whose first words are as traced, and
 * the flag they load is the firmware's.
 * @param read reads the VSH's memory
 * @return 1 when all of that holds, else 0
 */
int login_hook_traced(login_word_reader read);

#endif
