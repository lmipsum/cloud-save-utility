// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin (4.88), as the focus moves to a row (0x4d6dc): the row's delegate's option text
// (its savedata delegate's 0x11ce50: explore_plugin's msg_option_with_icon, 0x72b74), or an empty
// text, goes to entry 22 of xmb_plugin's interface 'XMB2'. xmb_plugin (its 0x5450, 0x99e4) drops
// the guide it shows, keeps the text and, a second later (timer 0x138d), shows it with vshcommon's
// operation guide (F55812AE, then F1918912 for 3 s) when the text is not empty. Measured: the guide
// shows 1.0-1.2 s after the focus moved and goes 3.4 s later. The entry is called only once its
// code is the traced one, within xmb_plugin's code as its first entry's is.
#include "option_guide.h"

#include <stddef.h>
#include <stdint.h>

#include "csu_log.h"
#include "paf.h"
#include "traced_code.h"
#include "vsh_plugins.h"

#define FIRST_ENTRY 0
#define SET_GUIDE_ENTRY 22
#define OPTION_TEXT "msg_option_with_icon"
// xmb_plugin's code is far smaller than this; both entries are in it.
#define CODE_SPAN 0x40000u
#define BRANCH 0xfc000003u

// xmb_plugin 0x5450: lis r9; mflr r0; stdu r1,-0x70(r1); std r0,0x80(r1); mr r4,r3;
// lwz r3,(r9); bl 0x99e4.
static const traced_word kSetGuide[] = {
    {0x00, 0x3d200000u, TRACED_IMMEDIATE}, {0x04, 0x7c0802a6u, TRACED_WHOLE},
    {0x08, 0xf821ff91u, TRACED_WHOLE},     {0x0c, 0xf8010080u, TRACED_WHOLE},
    {0x10, 0x7c641b78u, TRACED_WHOLE},     {0x14, 0x80690000u, TRACED_IMMEDIATE},
    {0x18, 0x48000001u, BRANCH},
};

/** The guide's entry of xmb_plugin's interface, when its code is the traced one; NULL else. */
static const function_descriptor *set_guide_entry(void)
{
    const int xmb = View_Find(VSH_XMB_PLUGIN);
    const function_descriptor *const *entries =
        xmb != 0 ? (const function_descriptor *const *)plugin_GetInterface(xmb, VSH_XMB2_INTERFACE)
                 : NULL;
    const function_descriptor *first = entries != NULL ? entries[FIRST_ENTRY] : NULL;
    const function_descriptor *entry = entries != NULL ? entries[SET_GUIDE_ENTRY] : NULL;
    if (first == NULL || entry == NULL || (entry->code & 3u) != 0 ||
        entry->code - first->code + CODE_SPAN > 2 * CODE_SPAN)
    {
        return NULL;
    }
    if (!traced_code_matches((const uint32_t *)(uintptr_t)entry->code, kSetGuide,
                             sizeof kSetGuide / sizeof kSetGuide[0]))
    {
        csu_log("xmb_plugin's option guide not as traced");
        return NULL;
    }
    return entry;
}

void option_guide_ask(int shown)
{
    static const unsigned short kNone[] = {0};
    const int explore = View_Find(VSH_EXPLORE_PLUGIN);
    const unsigned short *text =
        shown && explore != 0 ? View_GetString(explore, OPTION_TEXT) : kNone;
    const function_descriptor *entry = set_guide_entry();
    if (entry == NULL || text == NULL)
    {
        return;
    }
    typedef void (*set_guide)(const unsigned short *text);
    ((set_guide)(const void *)entry)(text);
}
