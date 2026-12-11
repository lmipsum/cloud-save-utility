// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The addresses are ELF addresses in the module named, whose code is relocated at load:
 * explore_plugin's and xmb_plugin's as traced on 4.82/4.88; ps3_savedata_plugin's firmware is not
 * recorded.
 *
 * explore_plugin's Information (0x3f808, 0x3f48c) turns the XMB into its full-screen backdrop
 * through xmb_plugin's interface "XMB2", entry 7, called with (flags, mask): (0x200, 0x3c0) on
 * open, which fades the bar and the columns away, and (0x40, 0x3c0) on close.
 * ps3_savedata_plugin shows its pages, the delete question among them (0x1e7c8), with
 * (0x400, 0xc00), and puts the XMB back with (0x40, 0xdc0). Before its copy of one save asks
 * whether to overwrite the save at the destination (0x8384, 0x8600), it sets (0, 0xdc0), which
 * leaves the wallpaper alone. The mask 0xdc0 does not cover Information's 0x200, so each look is
 * put back with the mask of its own close, or Information's look stays on.
 *
 * Information also moves explore_plugin (layer 2) to the top of xmb_plugin's "XMM0" layers
 * (entry 8), which makes explore_plugin the active view. The save menu's pages never do that, or
 * the input would go to explore_plugin. Entry 7's code is checked word by word before it is
 * called; a relocated immediate is checked by its opcode and registers only.
 */
#include "xmb_backdrop.h"

#include <stddef.h>
#include <stdint.h>

#include "csu_log.h"
#include "firmware_code_check.h"
#include "paf.h"
#include "ppu_code.h"
#include "vsh_plugins.h"

/**
 * @name xmb_plugin's display mode: its entry in "XMB2" and its (flags, mask) pairs, as above
 * @{
 */
#define DISPLAY_MODE_ENTRY 7
#define DISPLAY_INFO 0x200
#define DISPLAY_INFO_MASK 0x3c0
#define DISPLAY_UTILITY 0x400
#define DISPLAY_UTILITY_MASK 0xc00
#define DISPLAY_NORMAL 0x40
#define DISPLAY_NONE 0
#define DISPLAY_UTILITY_CLEAR_MASK 0xdc0
/** @} */

/**
 * The display mode's first words as traced (xmb_plugin, 4.82/4.88, ELF 0x2838):
 * stdu r1,-0x290(r1); mflr r0; std r29,0x238(r1); lis r29,state@ha; stfd f29,0x278(r1);
 * std r0,0x2a0(r1); std r18,0x1e0(r1); mr r18,r3.
 */
static const firmware_code_check_word kDisplayMode[] = {
    {0x00, 0xf821fd71u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x04, 0x7c0802a6u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x08, 0xfba10238u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x0c, 0x3fa00000u, FIRMWARE_CODE_CHECK_IMMEDIATE},
    {0x10, 0xdba10278u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x14, 0xf80102a0u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x18, 0xfa4101e0u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x1c, 0x7c721b78u, FIRMWARE_CODE_CHECK_WHOLE},
};

#define WORDS(code) (sizeof code / sizeof code[0])

/**
 * One of xmb_plugin's interface entries, once its code is the traced one.
 * @param interface the interface's id
 * @param entry the entry's index in the interface's table
 * @param code the words the entry's code must start with
 * @param count code's words
 * @return the entry's function descriptor; NULL when xmb_plugin, the interface or the entry is
 *         missing, or the code differs
 */
static const void *xmb_entry(int interface, int entry, const firmware_code_check_word *code,
                             size_t count)
{
    const int xmb = View_Find(VSH_XMB_PLUGIN);
    const void *const *table =
        xmb != 0 ? (const void *const *)plugin_GetInterface(xmb, interface) : NULL;
    const void *function = table != NULL ? table[entry] : NULL;
    if (function == NULL)
    {
        return NULL;
    }
    const function_descriptor *descriptor = (const function_descriptor *)function;
    return firmware_code_check_matches((const uint32_t *)(uintptr_t)descriptor->code, code, count)
               ? function
               : NULL;
}

/**
 * Calls xmb_plugin's display mode with flags and a mask, once its code is the traced one.
 * @return 1 when it was called; 0, logged, when it was not
 */
static int display_mode(int flags, int mask)
{
    typedef void (*display_mode_function)(int flags, int mask);
    const void *function =
        xmb_entry(VSH_XMB2_INTERFACE, DISPLAY_MODE_ENTRY, kDisplayMode, WORDS(kDisplayMode));
    if (function == NULL)
    {
        csu_log("XMB display mode skipped: not as traced");
        return 0;
    }
    ((display_mode_function)function)(flags, mask);
    return 1;
}

int xmb_backdrop_set(enum xmb_backdrop backdrop)
{
    switch (backdrop)
    {
    case XMB_BACKDROP_INFO:
        return display_mode(DISPLAY_INFO, DISPLAY_INFO_MASK);
    case XMB_BACKDROP_NONE:
        return display_mode(DISPLAY_NONE, DISPLAY_UTILITY_CLEAR_MASK);
    case XMB_BACKDROP_UTILITY:
    default:
        return display_mode(DISPLAY_UTILITY, DISPLAY_UTILITY_MASK);
    }
}

int xmb_backdrop_clear(enum xmb_backdrop backdrop)
{
    return backdrop == XMB_BACKDROP_INFO ? display_mode(DISPLAY_NORMAL, DISPLAY_INFO_MASK)
                                         : display_mode(DISPLAY_NORMAL, DISPLAY_UTILITY_CLEAR_MASK);
}
