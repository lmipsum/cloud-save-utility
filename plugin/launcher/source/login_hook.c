// SPDX-License-Identifier: GPL-3.0-or-later
#include "login_hook.h"

#include <stddef.h>
#include <stdint.h>
#include <sys/systime.h>

#include "csu_log.h"
#include "current_lists.h"
#include "login_xmb.h"
#include "traced_code.h"
#include "vsh_memory.h"

// A call that took the hook's word just before it went is out of the module's code well within
// this: the entry maps a path, then leaves for LoginXMB.
static const unsigned int kRemoveGraceMicroseconds = 500000;

// LoginXMB's first words as traced: lis r9,0x71; mflr r0; stdu r1,-144(r1); std r0,160(r1);
// std r31,136(r1); mr r31,r3; lwz r0,flag(r9), the flag of a login under way (login_firmware).
static const traced_word kLoginXmbCode[] = {
    {0x00, 0x3d200071u, TRACED_WHOLE},     {0x04, 0x7c0802a6u, TRACED_WHOLE},
    {0x08, 0xf821ff71u, TRACED_WHOLE},     {0x0c, 0xf80100a0u, TRACED_WHOLE},
    {0x10, 0xfbe10088u, TRACED_WHOLE},     {0x14, 0x7c7f1b78u, TRACED_WHOLE},
    {0x18, 0x80090000u, TRACED_IMMEDIATE},
};

/** What tells the traced firmwares' LoginXMB apart. */
typedef struct
{
    uint32_t toc;       // its descriptor's TOC word
    uint32_t under_way; // the flag of a login under way, while which it returns at once
} login_firmware;

static const login_firmware kFirmwares[] = {
    {0x6F5550u, 0x710C98u}, // 4.82
    {0x6F5558u, 0x710F48u}, // 4.88
};

/** The traced firmware whose LoginXMB descriptor's TOC word this is; NULL for none. */
static const login_firmware *firmware_of(uint32_t toc)
{
    for (size_t i = 0; i < sizeof kFirmwares / sizeof kFirmwares[0]; ++i)
    {
        if (kFirmwares[i].toc == toc)
        {
            return &kFirmwares[i];
        }
    }
    return NULL;
}

/** The hook's entry (login_hook_entry.S), code without a descriptor of its own. */
extern const uint32_t login_hook_entry[];

void login_hook_on_login(int32_t user);

/**
 * What a login runs through the entry before LoginXMB: the folder row's lists mapped to the user
 * who logs in, unless a login is under way already, which LoginXMB keeps to.
 */
void login_hook_on_login(int32_t user)
{
    const login_firmware *firmware = firmware_of(memory_word(LOGIN_XMB_DESCRIPTOR + 4));
    if (firmware != NULL && memory_word(firmware->under_way) == 0)
    {
        current_lists_follow(user);
    }
}

/** The descriptor's code word while hooked. */
static uint32_t entry_word(void)
{
    return (uint32_t)(uintptr_t)login_hook_entry;
}

int login_hook_install(void)
{
    if (memory_word(LOGIN_XMB_DESCRIPTOR) == entry_word())
    {
        csu_log("login hook: in place already");
        return 1;
    }
    const login_firmware *firmware = firmware_of(memory_word(LOGIN_XMB_DESCRIPTOR + 4));
    const int traced =
        firmware != NULL && memory_word(LOGIN_XMB_DESCRIPTOR) == (uint32_t)LOGIN_XMB_CODE &&
        traced_code_matches((const uint32_t *)(uintptr_t)LOGIN_XMB_CODE, kLoginXmbCode,
                            sizeof kLoginXmbCode / sizeof kLoginXmbCode[0]) &&
        (memory_word(LOGIN_XMB_CODE + 0x18) & 0xffffu) == (firmware->under_way & 0xffffu);
    if (!traced)
    {
        csu_log("login hook: not the firmware traced, logins are not followed");
        return 0;
    }
    memory_set_word(LOGIN_XMB_DESCRIPTOR, entry_word());
    csu_log("login hook: in place");
    return 1;
}

void login_hook_remove(void)
{
    if (memory_word(LOGIN_XMB_DESCRIPTOR) != entry_word())
    {
        return;
    }
    memory_set_word(LOGIN_XMB_DESCRIPTOR, (uint32_t)LOGIN_XMB_CODE);
    sysUsleep(kRemoveGraceMicroseconds);
    csu_log("login hook: taken away");
}
