// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Where vsh.self keeps LoginXMB (vshmain export 0xD609A2F6, void (int user, bool connected)), as
 * traced in 4.82 and 4.88, which both keep it here: its function descriptor, in vsh.self's
 * writable data, which the export table's stub slot names, and its code. vsh.self is loaded where
 * its ELF says, so these hold as they are. Plain numbers, as login_hook_entry.S uses them too.
 */

#ifndef CSU_LOGIN_XMB_H
#define CSU_LOGIN_XMB_H

/** LoginXMB's function descriptor; the hook swaps its first word, the code address. */
#define LOGIN_XMB_DESCRIPTOR 0x6D6230
/** LoginXMB's first instruction, which the descriptor's code word holds unhooked. */
#define LOGIN_XMB_CODE 0xD826C

#endif
