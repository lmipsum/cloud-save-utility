// SPDX-License-Identifier: GPL-3.0-or-later
#include "login_hook.h"

#include <stddef.h>
#include <stdint.h>
#include <sys/systime.h>

#include "csu_log.h"
#include "current_lists.h"
#include "login_hook_rule.h"
#include "login_xmb.h"
#include "vsh_memory.h"

/**
 * How long login_hook_remove waits after the code word went back. A call that took the hook's
 * word just before is out of the module's code well within this: the entry maps a path, then
 * leaves for LoginXMB.
 */
static const unsigned int kRemoveGraceMicroseconds = 500000;

/** Reads a word of the VSH's memory at its run-time address (login_word_reader). */
static uint32_t vsh_word(uint32_t address)
{
    return memory_word(address);
}

/** The hook's entry (login_hook_entry.S), code without a descriptor of its own. */
extern const uint32_t login_hook_entry[];

void login_hook_on_login(int32_t user);

/**
 * What a login runs through the entry before LoginXMB: the folder row's lists mapped to the user
 * who logs in, unless a login is under way already, in which case LoginXMB returns at once too.
 * Runs on the thread that calls LoginXMB, with the module's TOC. Not static, as
 * login_hook_entry.S calls it by its name.
 * @param user the user who logs in
 */
void login_hook_on_login(int32_t user)
{
    const login_firmware *firmware = login_hook_firmware(vsh_word);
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
    if (!login_hook_traced(vsh_word))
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
