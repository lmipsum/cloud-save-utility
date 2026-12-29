// SPDX-License-Identifier: GPL-3.0-or-later
// The login hook's entry (login_hook.h), which LoginXMB's descriptor points to while hooked. It is
// called with the VSH's TOC in r2, as only the descriptor's code word is the hook's, and with the
// login's arguments in r3 (the user) and r4. It calls login_hook_on_login with the user through
// the module's own descriptor, so with the module's TOC. Then it restores the caller's TOC,
// arguments and return address and branches to LoginXMB's code (login_xmb.h, vsh.self 4.82/4.88),
// which returns to the caller itself: once the map is made, nothing returns into the module.

#include "login_xmb.h"

    .section ".text.login_hook_entry","ax",@progbits
    .align 2
    .globl login_hook_entry
    .type login_hook_entry,@function
login_hook_entry:
    // The return address goes to the caller's frame (ABI slot 16), and a 128-byte frame of the
    // entry's own keeps the arguments above the ABI's 112-byte header and parameter area, and the
    // VSH's TOC in the frame's TOC slot (40).
    mflr 0
    std 0,16(1)
    stdu 1,-128(1)
    std 3,112(1)
    std 4,120(1)
    stw 2,40(1)
    // bl to the next word: the link register then holds the address of label 1, from which the
    // literal at label 2 is found.
    bl 1f
1:  mflr 11
    lwz 11,(2f-1b)(11)
    // A descriptor here is two 32-bit words: the code address, then the TOC. r3 still holds the
    // user.
    lwz 12,0(11)
    mtctr 12
    lwz 2,4(11)
    bctrl
    // The caller's arguments, TOC, frame and return address, as they came in.
    ld 3,112(1)
    ld 4,120(1)
    lwz 2,40(1)
    addi 1,1,128
    ld 0,16(1)
    mtlr 0
    // A branch, not a call, so that LoginXMB returns to the login's caller.
    lis 12,LOGIN_XMB_CODE@h
    ori 12,12,LOGIN_XMB_CODE@l
    mtctr 12
    bctr
    .align 2
// login_hook_on_login's descriptor, as the module's loader relocates it.
2:  .long login_hook_on_login
    .size login_hook_entry,.-login_hook_entry
