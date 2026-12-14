// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The addresses are ELF addresses in the module named: explore_plugin's as traced on 4.82/4.88;
 * xmb_plugin's firmware is not recorded.
 *
 * explore_plugin hands xmb_plugin its categories through the view interface 'CAT0'
 * (explore_plugin 0x1b5e0). The interface's +0x20 is FocusIn(category, focused item, event)
 * (explore_plugin 0x1ba6c), which focuses the category's entry, taking the focus from any other
 * entry, and focuses the category's open lists. xmb_plugin calls FocusIn (xmb_plugin 0x7e18,
 * 0x8adc) with three arguments: the focused category of its PhXmBar, which the bar keeps at
 * +0x2a8 (read at xmb_plugin 0x3e8); the bar's GetFocusedItemIndex(-1) (xmb_plugin 0x497c); and
 * no event. explore_plugin's list dialog focuses an entry of its own as it opens
 * (explore_plugin 0x33a54) and leaves that entry focused as it closes (explore_plugin 0x338cc).
 */
#include "xmb_category.h"

#include <stddef.h>
#include <stdint.h>

#include "explore_command.h"
#include "csu_log.h"
#include "paf.h"
#include "vtable.h"
#include "widget_tree.h"
#include "vsh_plugins.h"

#define CATEGORY_INTERFACE 0x43415430 ///< 'CAT0'
#define CATEGORY_FOCUS_IN_SLOT 8      ///< FocusIn's index: the interface's +0x20
#define BAR_PAGE VSH_XMB_PAGE
#define BAR_FOCUSED_CATEGORY 0x2a8 ///< The PhXmBar's word of its focused category.
#define CURRENT_CATEGORY (-1)      ///< GetFocusedItemIndex's argument, as xmb_plugin passes it.

/** The XMB's bar of categories; NULL when xmb_plugin shows none. */
static void *xmb_bar(void)
{
    const int xmb = View_Find(VSH_XMB_PLUGIN);
    void *root = xmb != 0 ? View_PageRoot(xmb, BAR_PAGE) : NULL;
    void *bar = NULL;
    return root != NULL && widget_tree_find(root, PhXmBar_WidgetType(), &bar, 1) == 1 ? bar : NULL;
}

void xmb_category_refocus(void)
{
    void *bar = xmb_bar();
    const void *const *categories = explore_interface(CATEGORY_INTERFACE);
    if (bar == NULL || categories == NULL || categories[CATEGORY_FOCUS_IN_SLOT] == NULL)
    {
        csu_log("category not refocused");
        return;
    }
    const int category = (int)object_word(bar, BAR_FOCUSED_CATEGORY);
    const int item = PhXmBar_GetFocusedItemIndex(bar, CURRENT_CATEGORY);
    typedef void (*focus_in)(int category, int item, void *event);
    ((focus_in)categories[CATEGORY_FOCUS_IN_SLOT])(category, item, NULL);
}
