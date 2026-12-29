// SPDX-License-Identifier: GPL-3.0-or-later
#include "login_hook_rule.h"

#include <stddef.h>

#include "firmware_code_check.h"
#include "login_xmb.h"
#include "ppu_code.h"

/**
 * LoginXMB's first words as traced in vsh.self 4.82 and 4.88 alike: lis r9,0x71; mflr r0;
 * stdu r1,-144(r1); std r0,160(r1); std r31,136(r1); mr r31,r3; lwz r0,flag(r9), which loads the
 * flag of a login under way (login_firmware). The last word's immediate differs by firmware.
 */
static const firmware_code_check_word kLoginXmbCode[] = {
    {0x00, 0x3d200071u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x04, 0x7c0802a6u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x08, 0xf821ff71u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x0c, 0xf80100a0u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x10, 0xfbe10088u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x14, 0x7c7f1b78u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x18, LWZ_R0_R9, FIRMWARE_CODE_CHECK_IMMEDIATE},
};

#define LOGIN_XMB_WORDS (sizeof kLoginXmbCode / sizeof kLoginXmbCode[0])
/** The word that loads the flag of a login under way: the traced words' last. */
#define FLAG_LOAD (LOGIN_XMB_WORDS - 1)
/** The low half of the flag's address, which the flag's load holds as its immediate. */
#define LOW_HALF 0xffffu
/** Where the descriptor keeps its TOC word, after its code word. */
#define DESCRIPTOR_TOC (LOGIN_XMB_DESCRIPTOR + 4)

/**
 * The traced firmwares: vsh.self's TOC and the flag's address, run-time addresses (vsh.self is
 * loaded where its ELF says).
 */
static const login_firmware kFirmwares[] = {
    {0x6F5550u, 0x710C98u}, // 4.82
    {0x6F5558u, 0x710F48u}, // 4.88
};

const login_firmware *login_hook_firmware(login_word_reader read)
{
    const uint32_t toc = read(DESCRIPTOR_TOC);
    for (size_t i = 0; i < sizeof kFirmwares / sizeof kFirmwares[0]; ++i)
    {
        if (kFirmwares[i].toc == toc)
        {
            return &kFirmwares[i];
        }
    }
    return NULL;
}

/**
 * Whether LoginXMB's first words are as traced, each by its mask.
 * @param read reads the VSH's memory
 */
static int code_traced(login_word_reader read)
{
    for (size_t i = 0; i < LOGIN_XMB_WORDS; ++i)
    {
        if ((read(LOGIN_XMB_CODE + kLoginXmbCode[i].offset) & kLoginXmbCode[i].mask) !=
            kLoginXmbCode[i].word)
        {
            return 0;
        }
    }
    return 1;
}

int login_hook_traced(login_word_reader read)
{
    const login_firmware *firmware = login_hook_firmware(read);
    return firmware != NULL && read(LOGIN_XMB_DESCRIPTOR) == (uint32_t)LOGIN_XMB_CODE &&
           code_traced(read) &&
           (read(LOGIN_XMB_CODE + kLoginXmbCode[FLAG_LOAD].offset) & LOW_HALF) ==
               (firmware->under_way & LOW_HALF);
}
