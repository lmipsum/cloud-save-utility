// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH's vshmain library, as the launcher imports it by NID (its stubs/ exports.yml).
 */

#ifndef CSU_VSHMAIN_H
#define CSU_VSHMAIN_H

#include <stdint.h>

/** vsh::GetCooperationMode (vshmain_EB757101): 0 while the XMB runs, else a game runs. */
uint32_t vsh_cooperation_mode(void);

#endif
