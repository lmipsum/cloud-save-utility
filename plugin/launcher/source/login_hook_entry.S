// SPDX-License-Identifier: GPL-3.0-or-later
// The login hook's entry (login_hook.h), which LoginXMB's descriptor points to while hooked: it is
// called with the VSH's TOC in r2, as only the descriptor's code word is the hook's, and the
// login's arguments in r3 and r4. It calls login_hook_on_login with the user through the module's
// own descriptor, so with the module's TOC, then gives the caller's TOC, arguments and return
// address back and branches to LoginXMB, which returns to the caller itself: once the map is made,
// nothing returns into the module.

#include "login_xmb.h"

    .section ".text.login_hook_entry","ax",@progbits
    .align 2
    .globl login_hook_entry
    .type login_hook_entry,@function
login_hook_entry:
    mflr 0
    std 0,16(1)
    stdu 1,-128(1)
    std 3,112(1)
    std 4,120(1)
    stw 2,40(1)
    bl 1f
1:  mflr 11
    lwz 11,(2f-1b)(11)
    lwz 12,0(11)
    mtctr 12
    lwz 2,4(11)
    bctrl
    ld 3,112(1)
    ld 4,120(1)
    lwz 2,40(1)
    addi 1,1,128
    ld 0,16(1)
    mtlr 0
    lis 12,LOGIN_XMB_CODE@h
    ori 12,12,LOGIN_XMB_CODE@l
    mtctr 12
    bctr
    .align 2
// login_hook_on_login's descriptor, as the module's loader relocates it.
2:  .long login_hook_on_login
    .size login_hook_entry,.-login_hook_entry
